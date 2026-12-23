# Wet surfaces

2026-12-23. `--set wet=0..1`, on with rain. Built and tested on the CPU by an agent, run on the
GPU by the main session. Rain itself: `2026-12-23-rain-design.md`.

## What one should see

Asphalt between the puddles shines; signs and lamps lie on it as long, soft streaks, broken by the
grain. Stone and brick that rain reaches are darker and richer in colour. Smooth things carry drops.
Under roofs it is dry, with a soft, irregular border. Walls are wet at the foot and in streaks. The
reference shows the same. Without rain every picture stays as it is, bit for bit, and costs nothing.

## Three questions

**How wet is a point?** `wetness` in `wet.slang`, from the map of the rain, the way the surface
faces, its height above the ground in front, and a slow noise. The map gets a second number per
square: how far it is to the next square where rain gets lower, the *shelter*. Rain in gusts drifts, so
it reaches further under a high roof than under a low one, about 12 cm per metre. One look at four squares
answers both *open?* and *how deep under the roof?*, where a blur would need dozens.

**What does water do to a material?** `wetted` in `wet.slang`.
- *Darker.* A film of water sends light that comes back from below down again: of diffuse light
  p = 1 - (1 - R) / n^2 = 0.472, with R = 0.066 the mean Fresnel reflectance from outside and n = 1.33
  (Angstrom 1925; Lekner and Dorf 1988). So a becomes a (1 - p) / (1 - p a): 0.05 keeps 54 %, 0.5 keeps 69 %, and
  colours get richer because their weak channels lose more. Nothing in this is chosen.
- *Only what is porous.* Paint, glass and glaze have such a boundary already. How porous a material is
  cannot be told from its roughness: in our lane red brick has 0.36, enamel 0.38. So materials say it: `extras.porosity`
  in the glTF file, written by our own tools. Without it: a guess from roughness, 0 for metals.
- *Smoother.* The film fills the finest bumps: lower roughness, a flatter normal map, more so on level ground.

**What stands on it?** Drops on what is not porous: spheres in a grid of cells in space, cut by the surface. No
texture coordinates, no seams, any curvature, one random number per cell. What moves asks in the
space of its object, what bends in its texture coordinates, so drops stick. Drops finer than the pixel or the cone of
the ray turn into roughness of the same slope variance.

## Where

In the functions that every reader of a surface passes: `surface_of` (rasterizer) and `rain_on` in `path_surface.slang`
(reference, fast and real-time paths, CPU tools), at every bounce. Ray Reconstruction's guides and our denoiser read the
G-buffer and need nothing. The path shaders get it as a variant (specialization constant), so that dry scenes keep theirs.

**Splashes**: from the drops that make the rings, so a ring has its splash. Drawn after the upscaler, as the
rings are, by tiles.

## Limits and tests

0.25 ms for wetness and drops, 0.1 ms for splashes at 1920x1080. Swim at most 10 % worse on the street.
- Darkening against a double-precision integral of Fresnel's equations; nothing gets brighter; metals and glaze unchanged.
- Shelter against brute force; every read inside the map, also for positions that are not numbers.
- Rasterizer, reference, fast and real-time paths show the same wet picture; `rain=0` bit for bit.
- Drops: mean slope variance the same near and far; they move with what they sit on.
- Deliberate mistakes 210 to 219.

## Left out

Things getting wet or drying over time, drops that run, water that drips from edges, wetness of what stands under a
roof that moves.
