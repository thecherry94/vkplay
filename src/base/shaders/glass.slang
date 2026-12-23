// Thin glass: a pane whose two faces are so close together that light comes
// out where it went in, in the same direction. Only arithmetic; finding panes
// is the business of raytrace.slang and pane_sheets.slang. src/base/reference has the same in double
// precision, from other formulas.
module glass;

// As many panes one ray passes. The next one is a wall: far more than a street
// needs, and few enough that a mistake keeps no GPU busy.
public static const uint MAX_PANES = 8;

// Deliberate mistakes (--set break=N); more are where glass is used.
public static const uint kOneFace = 190,        // only the front of the pane mirrors
                         kPassesAll = 191,      // what it mirrors is not missing in what passes
                         kNoTint = 192,
                         kPanesBlock = 193,     // shadow rays end at panes
                         kWeighedFromPane = 194; // a lamp behind it is weighed as if the ray had begun at the pane

// book-begin: fresnel
// The share of light that one face of glass throws back, after Fresnel: x for
// light that swings along the surface, y for the rest. Daylight is half of
// each. (Schlick's fit, which pbr.slang uses for everything else, is up to 23 %
// too low around 55 degrees, and that is how one sees the windows along a
// street.) `cosine`: of the angle to the normal, outside. From inside, the same light
// meets the other face with the same shares.
public float2 face_mirrors(float cosine, float refraction)
{
    const float c = saturate(cosine), g = sqrt(max(refraction * refraction - 1 + c * c, 0));
    const float s = (g - c) / max(g + c, 1e-6), p = s * (c * (g + c) - 1) / (c * (g - c) + 1);
    return float2(s * s, p * p);
}
// book-end: fresnel

// book-begin: pane
// Two faces: some of what enters is thrown back by the second face, some of
// that again by the first, and so on. All of it added up, F + (1 - F)^2 F
// (1 + F^2 + F^4 + ...), is 2 F / (1 + F). That holds for each half of the light
// by itself, since glass turns none into the other.
public struct Pane {
    public float mirrors;       // share of the light that is thrown back, in the colour it had
    public float3 passes;       // share that goes straight on,
    public float3 tint;         //   and what the glass itself leaves of it
};

public Pane pane_shares(float cosine, float refraction, float3 tint, uint mistake)
{
    const float2 f = face_mirrors(cosine, refraction);
    Pane pane;
    pane.mirrors = mistake == kOneFace ? 0.5 * (f.x + f.y) : f.x / (1 + f.x) + f.y / (1 + f.y);
    pane.tint = mistake == kNoTint ? float3(1) : tint;
    pane.passes = (mistake == kPassesAll ? 1 : 1 - pane.mirrors) * pane.tint;
    return pane;
}
// book-end: pane
