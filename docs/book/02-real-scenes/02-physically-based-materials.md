# Physically based materials

## Why

[Step 1](../01-interactive-core/08-simple-lighting.md) multiplied a colour
by the cosine of the angle to the sun. Every surface looked
like matte paint. Real ones differ in how they *reflect*: polished
steel, rough concrete and wet wood can have the same colour and look
nothing alike. A material model describes that with a few numbers which
mean the same under any light, so an object that looks right in one
scene looks right in all of them.

## The idea

**One question.** Light arrives at a point from one direction. How much of
it leaves towards the eye? Everything about the look of a surface is in
the answer. The function that gives it is called the **BRDF**: two
directions and the material go in, a number for each colour comes out.
(The letters stand for *bidirectional reflectance distribution function*;
"bidirectional" means the two directions.)

The matte paint of step 1 has the simplest BRDF there is: the same number
for every pair of directions. That of a real material has a shape. Below,
light comes in from the left, and the further the outline is from the
point it hits, the more light leaves that way:

{{diagram: diagrams/brdf-lobes.svg}}

**Two parts.** Light meets a surface and splits. Part is **reflected** at
the boundary. The rest **enters**, scatters, and leaves again in all
directions, coloured by the material (or, in a metal, is absorbed at
once). The first part is the long lobe in the picture, called *specular*;
the second is the round one, called *diffuse*.

**Tiny mirrors.** Up close the boundary is not flat but made of tiny
mirrors facing different ways, the *microfacets*. If nearly all face the
same way the surface is smooth and shows sharp reflections. If they are
spread out it is rough and the reflection blurs into a broad sheen.

A mirror sends light on at the angle at which it came. So of all the
facets only some can send light from a direction *l* to a viewer in
direction *v*: those whose own normal lies exactly halfway between the
two. That direction is called *h*, the **half vector**.

{{diagram: diagrams/microfacets.svg}}

This turns the question about reflection into three smaller ones, each
with a formula of its own:

- **D**: how many facets face along h?
- **V**: how many of those can the light reach and the viewer see?
- **F**: how much of the light does each of them reflect?

**Three numbers from the artist** decide all of it: **base colour**,
**roughness**, and whether the surface is **metal**.

## The details

In the formulas n is the surface normal, l points to the light, v to the
viewer, all of length one, and $n \cdot l$ is the cosine of the angle
between two of them. The light that leaves is

$$
L_\text{out} = f(l, v) \; (n \cdot l) \; L_\text{in}
$$

where f is the BRDF and $n \cdot l$ is Lambert's cosine from [First
light](../01-interactive-core/08-simple-lighting.md): tilted away, a
surface catches less light in the first place. The half vector is the
direction of the sum of the two others:

$$
h = \frac{l + v}{|l + v|}
$$

### D: how many facets face along h

$$
D = \frac{\alpha^2}{\pi \left( (n \cdot h)^2 (\alpha^2 - 1) + 1 \right)^2}
$$

This is the *GGX distribution*, with $\alpha = \text{roughness}^2$. It depends on one angle only, the one
between h and the normal: facets that lie like the surface itself are the
most common, the more tilted the rarer. For $n \cdot h = 1$ the formula
shrinks to $1 / (\pi \alpha^2)$, the height of the peak.

{{diagram: diagrams/ggx.svg}}

A smooth surface has a high and narrow peak, 199 at roughness 0.2, down to
half of it at 1.5° off the normal. At roughness 0.7 the peak is 1.33, and
half of it is reached at 21°. The mirrors are the same in total, only
spread out more. That is why a highlight on a smooth ball is small and
dazzling, and on a rough one large and dim. The curve has long tails,
which give highlights their glow. Its width is roughness *squared*, so
that equal steps in roughness look equal.

### V: how many of them take part

A facet does nothing for the picture if a neighbour keeps the light off
it, or stands between it and the viewer:

{{diagram: diagrams/hidden-facets.svg}}

The flatter the directions and the rougher the surface, the more is lost.
Smith's function estimates the share that remains, and our V is that share
divided by $4 (n \cdot l)(n \cdot v)$:

$$
V = \frac{0.5}{(n \cdot l) \, s(n \cdot v) + (n \cdot v) \, s(n \cdot l)}
$$

$$
s(x) = \sqrt{x^2 (1 - \alpha^2) + \alpha^2}
$$

The divisor comes from converting facet directions to light directions
(turn a mirror by 1° and the reflection moves by 2°). It is folded in
because it cancels against terms of Smith's function. Two cases show what
the formula does. For a perfectly smooth surface, α = 0, it is exactly
$1 / (4 (n \cdot l)(n \cdot v))$: nothing is hidden. For α = 1 with light
and viewer both 60° off the normal it is 0.5 instead of 1: half of the
facets are lost.

### F: how much each one reflects

$$
F = F_0 + (1 - F_0)(1 - v \cdot h)^5
$$

Look straight down into a lake and you see the bottom; look across it and
you see the sky. Every surface becomes a mirror at a grazing angle. This
is *Fresnel's law*, here in Schlick's approximation. $F_0$ is what is
reflected straight on: about 4 % for non-metals, grey. Metals reflect
their base colour.

{{diagram: diagrams/fresnel.svg}}

For a non-metal it stays near 4 % for a long time, is 7 % at 60° and 41 %
at 80°. The dashed line is the exact law for glass; the approximation is
never more than 4 percentage points away from it.

### All of it together

The reflected part is the product of the three, the scattered part a
constant with two corrections:

$$
f = D \, F \, V + f_\text{scattered}
$$

$$
f_\text{scattered} = (1 - \text{metal}) \, c \, k \, (1 - F(n \cdot l)) \, (1 - F(n \cdot v))
$$

$$
k = \frac{21}{20 \pi (1 - F_0)}
$$

with c the base colour and $F_0 = 0.04$ in the scattered part. What scatters
inside has crossed the boundary twice, once inwards and once outwards, and
each time only $1 - F$ got through. Where the odd 21/20 comes from is told
under [What went wrong](#what-went-wrong). A metal has no second part. The
division by π is there because light scattered evenly goes out over a
whole half of space: added up over all directions, weighted by their
cosine, "1 everywhere" makes π.

With numbers: roughness 0.4, base colour 0.5, not a metal, light from 45°
on the left.

| Viewer | D | F | V | DFV | scattered |
|--------|---|---|---|-----|-----------|
| 45° right | 12.4 | 0.042 | 0.494 | 0.258 | 0.160 |
| 30° right | 4.58 | 0.040 | 0.405 | 0.075 | 0.160 |
| above | 0.288 | 0.040 | 0.351 | 0.004 | 0.160 |

The first row is the mirror direction. F and V change little from row to
row; D makes the highlight. A single facet returns only 4 % of the light,
but where so many line up, that is more than all the light scattered from
inside.

### Light that meets several facets

D, F and V follow light to one facet. What that facet sends on may run into the
next one, and V counts it as lost. On smooth surfaces this hardly ever happens. A
rough white metal, which should return all light, loses up to 69 % of it
([measured below](#checking-it)). Since step 4 a third part puts it back
(Kulla and Conty, 2017).

If a facet mirror loses the share M(v) of the light on its way towards v, then
the term

$$
f_\text{several} = \frac{M(v) \, M(l)}{\pi \, M_\text{mean}}
$$

returns exactly that share, and swapping light and viewer changes nothing.
$M_\text{mean}$ is the mean of M over all directions, weighted by their cosine. M
has no closed form; a polynomial stands in for it, fitted so that it is never too
large and at most 0.011 too small. Below roughness 0.15 nothing is added, and
the full amount from 0.35 on: smooth surfaces lose light only at grazing angles,
and there the second reflection goes on forwards, not in all directions as the
term assumes. Coloured metals lose some of the extra light at every further
facet, so rough gold becomes not only brighter but more golden:

{{figure: figures/02-several-facets.png}}

The last ball has no material in its file. For glTF that means a white, fully
rough metal. (The shadows came with step 3 and have nothing to do with this.)
Both rows are cut out of the same picture, enlarged, once made with the program
of the tag `step-2-real-scenes` and once with today's:

    build/debug/vkplay.exe --scene model --camera 0,1.5,7,0,0 --screenshot shot.png

### Two rules every surface obeys

They can be tested without knowing the right answer:

- *Reciprocity*: swapping light and viewer changes nothing.
- *Energy conservation*: a surface never returns more light than it
  receives. Put a perfectly white one into uniform light from all sides
  and it must not come out brighter than its surroundings. This is the
  **furnace test**.

### Precision

For a smooth surface the highlight is so narrow that $1 - (n \cdot h)^2$
subtracts two numbers that agree in most of their digits. Computing the same
quantity as the squared length of n × h keeps them; the listing therefore
shows D in a form that looks different and is the same. Roughness is also held
at 0.045 or above.

A material rarely has the same three numbers everywhere. How they come
from pictures, and how a picture can even bend the normal n, is the
subject of the [next chapter](03-normal-maps-and-occlusion.md).

## In our code

{{code: src/base/shaders/pbr.slang#specular-terms}}

{{code: src/base/shaders/pbr.slang#brdf}}

## Checking it

The test `gpu_pbr` runs the module on the GPU, in a [compute
shader](../03-first-rays/01-acceleration-structures.md#the-details), a program
that runs there without drawing anything. 3844 combinations of directions,
roughness and metalness, half of them on a tilted surface, are compared with
formulas written separately in C++ in double precision: the largest relative
difference is 1.2·10⁻⁵. (For the light that meets several facets the formulas
take the shader's own fitted numbers, and 2 % are allowed for their mean. The fit
itself is compared with the sum over all directions that it stands for: at 45
angles and nine roughnesses from 0.3 to 1 it is between 0.0001 and 0.0091 too
small.)
Swapping light and viewer changes at most 5·10⁻⁶.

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

Until step 4 there was a second one. This is how much a white metal returned
before light that meets [several
facets](#light-that-meets-several-facets) was put back:

| one bounce only | 0.1 | 0.3 | 0.6 | 1.0 |
|---|---|---|---|---|
| metal, roughness 0.50 | 0.894 | 0.837 | 0.872 | 0.916 |
| metal, roughness 1.00 | 0.760 | 0.560 | 0.412 | 0.307 |

## What went wrong

**An allowance larger than what it was for.** The fit for light that meets several facets may be 0.011 off. The test
granted that to every *product* of two fitted numbers, and where these are small, at
roughness 0.6, that made 30 % of the term. The furnace test beside it was strict enough to
catch a bad fit, the comparison of single directions was not. Now the
fit is judged first and by itself, and then its numbers are taken at their word.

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

## Try it yourself

**1. Half the roughness.** The table with the numbers is for roughness 0.4. Work out its first row, the mirror direction, for roughness 0.2.
How much brighter does the middle of the highlight get? And where does all that light come from?

**2. White things in white light.** Four white boxes, two of plastic and two of metal, two of them open at the top, stand in light that is equally strong
from everywhere. What will the picture look like? (It is made by the [path tracer](../04-path-tracing/02-following-light.md) of part 4, because that
collects light from all directions.)

    vkplay --model assets/models/reference/furnace.gltf \
        --environment assets/models/reference/white.hdr --size 640x360 --set renderer=1 --set samples=200 \
        --set sun_strength=0 --set exposure=-1 --set tonemapper=2 --screenshot x.png

**3. The formula of the specification.** Now make the mistake that is told above. In `brdf_diffuse`, in `src/base/shaders/pbr.slang`, let the last line be

    return s.base_color * ((1 - s.metallic) * (1 - f_schlick(float3(kDielectricF0), dot(v, normalize(v + l))).x) / kPi);

Build, and make the same picture. Which boxes can be seen now, where are they brightest, and why there?
(`git checkout src/base/shaders/pbr.slang` takes it back.)

### Answers

**1.** D is 199 instead of 12.4 and DFV 4.18 instead of 0.258, 16 times as much: the peak goes with one over the *fourth* power of the roughness. No light has been
added. The highlight is also a quarter as wide in each direction: D falls to half at 1.5° off the normal instead of 6.0°.

**2.** An even grey, and hardly anything in it. Whatever returns exactly what it receives cannot be told from its surroundings. What one can still make out is
a little noise, and the inside of the open plastic box, up to a tenth too dark: there light goes from wall to wall, and the path tracer stops
after eight surfaces. With `--set bounces=16` 2 % are missing.

**3.** The two plastic ones, by their edges: sides that are seen at a flat angle are up to half as bright again as the light they stand in. There F has risen to
a full mirror, and the scattered part does not give way to it. Metal has no scattered part, so the metal boxes stay hidden.

## Further reading

- glTF 2.0 specification, appendix B
- Ashikhmin and Shirley, "An Anisotropic Phong BRDF Model", 2000
- Walter et al., "Microfacet Models for Refraction through Rough Surfaces", 2007
- Heitz, "Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs", 2014:
  <https://jcgt.org/published/0003/02/03/>
- "Physically Based Rendering in Filament", the documentation of Google's
  renderer: <https://google.github.io/filament/main/filament.html>
- Kulla and Conty, "Revisiting Physically Based Shading at Imageworks", 2017, in this course:
  <https://blog.selfshadow.com/publications/s2017-shading-course/>
