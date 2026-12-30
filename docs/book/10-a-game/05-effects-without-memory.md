# Effects without memory

## Why

A fight is made of short bright things: shots, beams, flashes, sparks, smoke, a shield that lights up where it is hit. There may be a thousand of them in one picture, and most live for less than a second.

[Fire and sparks](../05b-air-fire-water-glass/07-fire-and-sparks.md) can do some of that already, but it reads from a file, once, where something burns. A game wants to say at any moment: something bursts *here*.

And there is an enemy in our own house. The denoiser makes one picture out of what it has seen in many. A shot of 900 metres a second is somewhere else in each of them. It would be smeared or wiped out.

{{figure: figures/10-fight.png}}

    vkplay --scene space --set bot=1 --set seed=3 --frames 907 --size 1280x720 --screenshot out/fight.png

## The idea

**Draw them last.** Effects are laid over the finished picture, after the denoiser and in its full size. Nothing smears them, since nobody remembers them. The depth of the picture below says what stands before them.

**Remember nothing on the card.** Usually a graphics card keeps a list of particles and moves each a little in every frame. Ours keeps nothing. An effect is described by its birth: where, how fast, how bright, how large, how long. All that it is now follows from that and from the clock. The processor works it out anew for each frame and sends a list.

So nothing can be left over from a fight that has ended. Nothing depends on how many frames were drawn. And when [the middle of the world jumps](04-a-middle-that-travels.md), that is one addition for each birth.

**What is bright also has to give light.** A flash that leaves the hull beside it dark looks glued on. So the game puts [a lamp](../06-moving-worlds/12-lamps-that-come-and-go.md) where the brightest things are. The path tracer does the rest: an explosion throws moving shadows of a wing.

## The details

**Fast at first.** What bursts flies apart quickly and slows down. A cloud covers 70 % of its way in the first third of its life.

{{code: src/base/effects.cpp#effect-at}}

**Never thinner than a pixel.** A laser has a radius of 16 centimetres. At a kilometre that is a fifth of a pixel at 1440 lines, and it would come and go as pixels happen to hit it. Whatever has a radius of less than 0.8 pixels is drawn that wide, and as much fainter.

**Nor as thick as the picture.** The other end was found by a friend whose beam went past the camera. At 30 centimetres from the eye the same 16 centimetres fill half of the picture. That is right, and unbearable. So a line is never seen wider than six thousandths of its distance.

**Soft where it touches.** Two flat triangles that cut through a hull show a straight edge. The closer the surface behind it, the more an effect fades.

**Smoke comes last, or first.** Light can be added in any order. Smoke hides what is behind it, so everything is sorted, the farthest first.

**Dust.** Without anything close by one does not feel that one flies. Specks of dust stand still in space around the ship, in a cube of 180 metres that goes along with the eye. Those that it leaves behind come in again at the front. Each is drawn as a short line along the way of the ship.

{{code: src/scenes/space/fight_shown.cpp#dust}}

**A shield one sees only where it is hit.** It lies on the ship like a skin, and nothing of it shows but a spot of a few metres around the place where a shot lands. For that spot a net of 13 x 13 corners is made on the processor, from the same table of distances that the shot has asked. It grows from its middle: each corner goes one step farther along the surface than the one before it, and is put onto it. So the net runs around the edge of a wing as a cloth would:

{{code: src/scenes/space/shield_spot.cpp#shield-net}}

It is made once for each hit, in the ship's own space, and goes along with the ship from then on. The card draws six-sided cells on it. They are counted by places on the ship, so they stay where they are when the next shot lands beside the first. The weaker the shield, the more of them are dark.

{{code: src/base/shaders/effects.slang#shield-spot}}

## In our code

`effect_add` starts one, `effect_show` draws one for this frame only. {{code: src/base/effects.cpp#effects-draw}}

What an explosion is made of stands in the scene, since it is a matter of taste: a flash, seven fireballs, ten clouds, 45 sparks and a lamp. {{code: src/scenes/space/fight_shown.cpp#explode}}

**An engine** was one soft disc with a flame. In pictures of ships in Elite it is a grid of small points, so hot that they are white; around them a haze in the colour of the gas; and a thin line across, which the lens adds and the engine knows nothing about. So it is seven
points, two flames, two hazes and the line in two halves, each thin and running out. The line follows the picture's own right, not the ship's, and whoever looks into the nozzle sees more of it.

{{code: src/scenes/space/fight_shown.cpp#engine-burns}}

## Checking it

`effects_on_cpu` asks for size, place and brightness at given moments, fills the list beyond its 4096 places, and hands in numbers that are none. `stage_gpu_effects_shift` draws one of each kind before and after a jump of the middle, which must be the same picture; if they stay behind (`break=1015`) it is not.

To look at an explosion: `vkplay --scene space --set bursts=2`, one every two seconds.

A whole fight between bots, 15,000 pictures of 2560x1440 on the RTX 3080, takes 3.9 ms a picture in the median, and 4.5 in its worst second, with all effects, lamps and rays.

## What went wrong

**A fire like a circuit board.** Its lumps are noise in several sizes, added up. Such noise has its values at the corners of cubes, and the cubes of all sizes lay the same way. So the folds of all sizes ran along the same straight lines, and the first second of an explosion showed squares within squares. Now each size is turned about an odd axis before it is asked. That costs one multiplication with a small matrix.

**A ship in front of its own shield.** A shield used to be a flat picture of a ball, through the middle of the ship, and whatever lies nearer than that hid all of it. Around a small fighter nobody noticed. Around a ship of 35 metres one saw a black shape with a glow behind it. Two halves, one before the ship and one behind it, were the first repair. The second was to have no ball any more (above, *A shield one sees only where it is hit*). The black shape also had steps of three pixels at its edge, since the depths come from a picture with a third of the lines. Four of them around each place are asked now, and their answers mixed:

{{code: src/base/shaders/effects.slang#soft-edges}}

**The green wedge.** See above: the first film had a beam that covered half of the picture.

**A sun made of wool.** The sun was one large soft spot, and looked like a lamp in fog. Now it is a small hard disc, a bright glow around it and a very faint wide one. Between them they cover brightnesses of 5000 to 1, and an eye reads that as blinding.

**One's own shots came out of one's own back.** A shot is drawn as a line back to where it was 22 milliseconds ago. When it is younger than that, the line ends behind the ship. It may be no longer than the way it has flown.

**A sheet beside the ship.** The first net was flat and fell onto the ship from where it lay. Beyond a wing there is nothing to fall on, and 5 metres from the hull the table of distances ends and says the same everywhere, so nobody could tell which way down was. After a large hit half a net hung in space beside the engine. That is why it grows now.

**Sparks like rain.** The tail of a spark was as long as its way in a twentieth of a second. From a ship at 180 m/s that is 9 metres, all in the same direction. But whoever flies along sees only what the spark does on its own, and that is what its tail shows now.

**Points where there was a grille already.** The nozzles of the fighter are modelled, with a grille that glows. The seven points stood three metres behind it, in the air, and from above and behind one saw them below the nozzle. Now only ships without a grille get them. The line was one
beam with two sharp ends, right across one's own ship, in every picture of the whole flight; there it has a quarter of its strength.

## Further reading

- William Reeves, *Particle Systems: A Technique for Modeling a Class of Fuzzy Objects* (1983): where births, lives and chance as a way to draw fire come from.
