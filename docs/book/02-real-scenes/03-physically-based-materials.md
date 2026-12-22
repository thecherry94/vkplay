# Physically based materials

## Why

Step 1 multiplied a colour by the cosine of the angle to the sun. Every surface looked
like matte paint. Real ones differ in how they *reflect*: polished
steel, rough concrete and wet wood can have the same colour and look
nothing alike. A material model describes that with a few numbers which
mean the same under any light, so an object that looks right in one
scene looks right in all of them.

## The idea

Light meets a surface and splits. Part is **reflected** at the boundary.
The rest **enters**, scatters, and leaves again in all directions,
coloured by the material (or, in a metal, is absorbed at once).

Up close the boundary is not flat but made of tiny mirrors facing
different ways, the *microfacets*. If nearly all face the same way the
surface is smooth and shows sharp reflections. If they are spread out it
is rough and the reflection blurs into a broad sheen.

An artist describes a surface by three things: **base colour**,
**roughness**, and whether it is **metal**. The function that turns
these, plus a direction in and a direction out, into "how much light goes
that way" is called the BRDF.

## The details

The reflected part is D · F · V, with h the direction halfway between
light and viewer. Only facets facing along h can mirror one into the
other.

- **D**, how many facets face along h. The GGX distribution: a sharp
  peak with long tails, which gives highlights their glow. Its width is
  roughness squared, so that equal steps in roughness look equal.
- **V**, how many of those are neither hidden from the viewer nor in
  shadow (Smith's function), divided by 4 (n·l)(n·v). That factor comes
  from converting facet directions to light directions; it is folded in
  because it cancels against terms of Smith's function.
- **F**, how much each reflects: Fresnel's law in Schlick's
  approximation. About 4 % straight on for non-metals, everything at a
  grazing angle. Metals reflect their base colour.

**Two rules every surface obeys**, and which can be tested:

- *Reciprocity*: swapping light and viewer changes nothing.
- *Energy conservation*: a surface never returns more light than it
  receives. Put a perfectly white one into uniform light from all sides
  and it must not come out brighter than its surroundings. This is the
  **furnace test**.

**Precision.** For a smooth surface the highlight is so narrow that
1 − (n·h)² subtracts two numbers that agree in most of their digits.
Computing the same quantity as the squared length of n × h keeps them.
Roughness is also held at 0.045 or above.

## In our code

{{code: src/base/shaders/pbr.slang#specular-terms}}

{{code: src/base/shaders/pbr.slang#brdf}}

Both renderers, the one with the G-buffer and the path tracer, use this one
module.

## Checking it

The test `gpu_pbr` runs the module on the GPU, and `pbr_on_cpu` runs the
same file without one: the shader compiler can also write C++. 3844 combinations
of directions, roughness and metalness, half of them on a tilted
surface, are compared with formulas
written separately in C++ in double precision: the largest relative
difference is 1.2·10⁻⁵, beyond what the fitted polynomial is allowed to be
off. Swapping light and viewer changes at most 5·10⁻⁶.

The furnace, for a white surface; 1.000 is "returns exactly what it
receives". Columns are the cosine of the viewing angle, from grazing to
straight on:

| | 0.1 | 0.3 | 0.6 | 1.0 |
|---|---|---|---|---|
| non-metal, roughness 0.10 | 0.988 | 1.000 | 1.000 | 1.000 |
| non-metal, roughness 0.50 | 0.564 | 0.896 | 0.996 | 0.997 |
| non-metal, roughness 1.00 | 0.447 | 0.831 | 0.970 | 0.975 |
| metal, roughness 0.10 | 0.993 | 0.999 | 1.000 | 1.000 |
| metal, roughness 0.25 | 0.936 | 0.985 | 0.996 | 0.997 |
| metal, roughness 0.50 | 0.997 | 0.994 | 0.993 | 0.995 |
| metal, roughness 1.00 | 0.999 | 0.991 | 0.996 | 0.998 |

One loss shows here. Rough non-metal is too dark at grazing angles because
the diffuse part always gives up as much light as a *smooth* surface would
reflect there, and the rough reflection returns less than that.

Until step 4 there was a second one. The reflected part alone follows light
for one bounce between facets and forgets the rest:

| one bounce only | 0.1 | 0.3 | 0.6 | 1.0 |
|---|---|---|---|---|
| metal, roughness 0.50 | 0.894 | 0.837 | 0.872 | 0.916 |
| metal, roughness 1.00 | 0.760 | 0.560 | 0.412 | 0.307 |

The missing light is now put back (Kulla and Conty, 2017). If a facet
mirror loses the share M(v) of the light on its way towards v, then a term
M(v) M(l) / (π M̄), with M̄ the mean of M, returns exactly that share, and
swapping light and viewer changes nothing. M has no closed form; a
polynomial stands in for it, fitted so that it is never too large and at
most 0.011 too small. Below roughness 0.15 nothing is added, and the full
amount from 0.35 on: smooth surfaces lose light only at grazing angles, and
there the second reflection goes on forwards, not in all directions as the
term assumes. Coloured metals lose some of the extra light at every further
facet, so rough gold becomes not only brighter but more golden.

## What went wrong

**The standard formula created light.** The first version took the
diffuse part from the glTF specification: (1 − F(v·h)) · colour / π. It
matched the reference formulas to seven digits, and the furnace test
failed: a smooth white non-metal seen at a grazing angle returned
**1.535** times the light it received, at cosine 0.3 still 1.150. The
formula was transcribed correctly; the formula is the problem, and the
specification says so itself: appendix B notes that this simple mix does
not conserve energy. It was read for its formulas, not for its remarks. Light
that has scattered inside must cross the boundary twice, and F(v·h)
accounts for neither crossing. In a single picture the error is a
slightly bright edge. In a path tracer it is multiplied at every bounce.

The replacement charges for both crossings, (1 − F(n·l)) and
(1 − F(n·v)), an idea used by Ashikhmin and Shirley in a formula of
slightly different form. Averaged over all directions, weighted by the
cosine, (1 − cos)⁵ is 1/21, so a factor of 21/20 makes a smooth white
surface come out at exactly 1. The largest value is now 1.001.

A test that compares code with its own source formula cannot find this.
The one that asked a question about physics did.

## Further reading

- glTF 2.0 specification, appendix B
- Ashikhmin and Shirley, "An Anisotropic Phong BRDF Model", 2000
- Walter et al., "Microfacet Models for Refraction through Rough Surfaces", 2007
- Heitz, "Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs", 2014
- Kulla and Conty, "Revisiting Physically Based Shading at Imageworks", 2017
- Filament documentation, "Physically Based Rendering in Filament"
