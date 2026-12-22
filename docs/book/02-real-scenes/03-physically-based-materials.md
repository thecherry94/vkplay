# Physically based materials

## Why

Step 1 multiplied a colour by the angle to the sun. Every surface looked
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
  shadow (Smith's function).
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

## Checking it

The test `gpu_pbr` runs the module on the GPU. 1922 combinations
of directions, roughness and metalness are compared with formulas
written separately in C++ in double precision: the largest relative
difference is 7·10⁻⁷. Swapping light and viewer changes at most 5·10⁻⁶.

The furnace, for a white surface; 1.000 is "returns exactly what it
receives". Columns are the cosine of the viewing angle, from grazing to
straight on:

| | 0.1 | 0.3 | 0.6 | 1.0 |
|---|---|---|---|---|
| non-metal, roughness 0.10 | 0.988 | 1.000 | 1.000 | 1.000 |
| non-metal, roughness 0.50 | 0.563 | 0.895 | 0.996 | 0.997 |
| non-metal, roughness 1.00 | 0.446 | 0.829 | 0.968 | 0.972 |
| metal, roughness 0.10 | 0.993 | 0.999 | 1.000 | 1.000 |
| metal, roughness 0.50 | 0.894 | 0.837 | 0.872 | 0.916 |
| metal, roughness 1.00 | 0.760 | 0.560 | 0.412 | 0.307 |

Values below 1 for rough metal are a known limit of this model: it
follows light for one bounce between facets and forgets the rest, so
rough metal comes out too dark. There are corrections; the place for one
is the reference path tracer, where it can be judged.

## What went wrong

**The standard formula created light.** The first version took the
diffuse part from the glTF specification: (1 − F(v·h)) · colour / π. It
matched the reference formulas to seven digits, and the furnace test
failed: a smooth white non-metal seen at a grazing angle returned
**1.535** times the light it received, at cosine 0.3 still 1.150. The
formula was transcribed correctly; the formula is the problem. Light
that has scattered inside must cross the boundary twice, and F(v·h)
accounts for neither crossing. In a single picture the error is a
slightly bright edge. In a path tracer it is multiplied at every bounce.

The replacement, from Ashikhmin and Shirley, charges for both crossings,
(1 − F(n·l)) and (1 − F(n·v)), and is scaled so that a smooth white
surface comes out at exactly 1. The largest value is now 1.001.

A test that compares code with its own source formula cannot find this.
The one that asked a question about physics did.

## Further reading

- glTF 2.0 specification, appendix B
- Ashikhmin and Shirley, "An Anisotropic Phong BRDF Model", 2000
- Walter et al., "Microfacet Models for Refraction through Rough Surfaces", 2007
- Heitz, "Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs", 2014
- Filament documentation, "Physically Based Rendering in Filament"
