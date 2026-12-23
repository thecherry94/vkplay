# Glass: thin panes

Status: design for the branch `glass`, 2026-12-23. Decided by the coordinating session;
the points marked *code* are where the code asked for something else than the first plan.

## What a pane is

Thin, flat, clear: light goes straight on, nothing bends, nothing blurs. With F the share one face reflects
(Fresnel, unpolarised, exact and not Schlick's fit; index `ior`, usually 1.5), both faces and all bounces between them give

    mirrors = 2 F / (1 + F)        passes = (1 - mirrors) * tint

Straight on, 7.7 % and 92.3 %. A pane has no front and no back. It does not glow.

Files: `KHR_materials_transmission` without a texture on something that is not metal. The tint is the base colour with its
texture, `ior` comes from `KHR_materials_ior`. `KHR_materials_volume`: a warning, and drawn thin. A
factor below 0.5, a transmission texture or emission: opaque as before, with a warning. `alphaMode: BLEND` alone stays opaque.
Solid glass comes later. For it the material has room (`ior` is stored), and nothing else is prepared.

## In the scene

- **The loader splits** a mesh with both kinds of parts into two meshes and two placed nodes, panes in the second. Then
  a whole object of the acceleration structure is pane or not, and the rest of the engine (moving, skins, numbering) needs to know nothing.
- **Instance mask**: 1 = everything else, 2 = panes. All rays ask for 1 unless they say otherwise, so they never touch a pane.
  Panes are not opaque to the hardware, and their geometry is marked so that no candidate is reported twice: a pane counted twice would darken twice.
- A ray passes at most **8 panes**. The ninth is a wall.

## The reference (both path tracers)

At a pane chance decides: with probability `mirrors` the path is thrown back, by a white, smooth metal with the pane's
roughness, else it goes on, times the tint. The probability is the share, so nothing has to be weighted. *Code:* this way sun,
lamps and sky in the pane need no code of their own, since that metal gets its light like all others. Passing is no
bounce. For weighing lamps against chance, the ray still starts where it was last scattered, not at the pane. Shadow rays multiply by `passes` per pane.

Exact answers: a floor in the sun under a pane; one tinted pane in white light, `mirrors + passes`; two panes before a glowing wall,
`(1 - m) / (1 + m)`; the furnace, white; a lamp behind a pane, integrated on a grid.

## Real time

- The G-buffer leaves panes out. *Code:* they are **found by a ray** from the eye that sees only panes and ends at the
  G-buffer's depth, not drawn. One search gives the nearest pane and the product of all that light passes, in any order, without
  sorting, and it runs in our tests without a GPU. It is asked only inside the rectangles that the panes' boxes cover on the screen.
- *Code:* **the pane takes the mirror's place** in its pixel (`cs_mirrors`, the images `mirror_*`). Our denoiser already follows such
  pictures by the distance of what is seen in them. It is told of a pane by the sign of a number it
  reads anyway, since all its 32 bindings are taken. All light of the surface behind, diffuse and mirrored, shares the diffuse image there.
- In the pane: one ray, then glow, sun, and one shared ray for sky and lamp. Light that bounced further is asked for only by chance, with twice the share that the pane mirrors.
- `seen = passes * behind + mirrors * mirrored`, in `realtime_compose`. Only the nearest pane mirrors. Later rays: only what passes.
- Ray Reconstruction gets the sum. *Code:* depth, normals and mirror distance stay those of the surface behind, all three, as its guide asks
  (3.4.1: consistent), and the two albedos are blended: `passes * behind`, plus `mirrors` in the specular one.
- `renderer=0` goes on drawing panes as opaque plates that throw shadows.

**Order:** paths, denoiser, **glass**, fog and steam, upscaler, rings, rain. Glass comes before the fog because fog is laid over what
is behind the pane as far as that is away; in front of the pane that is right, and rooms behind panes are shallow. It comes
before the upscaler because its edges and its noise need smoothing. Rain falls in front of it, and the height map keeps it out of rooms.

## Cost

No panes: the shaders are compiled without them (a feature bit), no image, no pass, the same picture bit for bit. With panes in
the lane at 1920x1080, Ray Reconstruction, quality 1: at most 0.4 ms.

## Mistakes

190 one face instead of two; 191 the light that passes is not reduced by what is mirrored; 192 no tint; 193 shadow rays stop at panes;
194 lamps weighed from the pane; 195 mirrored light added without taking it from behind; 196 the mirror picture sticks to the pane; 197 later rays forget panes.

## Steps

1. Loader, masks, checks. 2. Reference and exact answers. 3. Real-time rays. 4. What the eye sees, denoiser, Ray Reconstruction. 5. The lane. 6. Measuring, chapter 6.5.
