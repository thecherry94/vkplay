// Clear bodies: solid glass and water, closed shapes that light goes into, is bent
// by, and comes out of again. Only arithmetic; following a ray through them is the
// business of pathtrace.slang and clear_paths.slang. src/base/reference has the same in
// double precision, from other formulas.
module clear;

import glass;

// As many faces of clear bodies one path passes or is thrown back by, all in
// all. A bottle has four on the way through.
public static const uint MAX_FACES = 32;

// Deliberate mistakes (--set break=N); more are where clear bodies are used.
public static const uint kStraightOn = 500,         // light is not bent
                         kNoAbsorption = 501,       // however thick it is, a body takes no light
                         kNoTotalReflection = 502,  // where all light is thrown back inside, it goes on as it was
                         kRadianceKept = 503;       // light is as dense inside as outside

// In the G-buffer the light that a surface sends out by itself has 1 in its fourth number. On a clear body,
// which sends out none, it is this and the number of the material.
public static const float kClearMark = 2;
// And a half more if a window pane stands before it.
public static const float kBehindWindow = 0.5;
public uint marked_material(float mark) { return uint(mark - kClearMark); }

// book-begin: snell
// The way on behind a face, by Snell's law: sin(inside) = sin(outside) / n. Along
// the face the direction only gets shorter by that factor, and what is missing to
// a length of 1 points through the face. `direction` and `n` have length 1, n points
// to where the light comes from; `ratio`: the index of refraction there, divided
// by that behind the face. False: there is no way on, all light is thrown back.
public bool bend(float3 direction, float3 n, float ratio, uint mistake, out float3 on)
{
    on = direction;
    if (mistake == kStraightOn) return true;
    const float towards = -dot(direction, n);
    const float left = 1 - ratio * ratio * (1 - towards * towards);
    if (left <= 0) return mistake == kNoTotalReflection;
    on = normalize(ratio * direction + (ratio * towards - sqrt(left)) * n);
    return true;
}
// book-end: snell

// The share of light that one face throws back; 1 where all of it is. The mean of
// both ways in which light swings: which of them a path carries nobody keeps.
public float face_share(float towards, float ratio, uint mistake)
{
    const float2 both = face_mirrors(towards, 1 / ratio);
    if (mistake == kNoTotalReflection && all(both >= 1)) return 0;
    return 0.5 * (both.x + both.y);
}

// book-begin: absorption
// What `metres` of a body leave of the light, if a centimetre leaves `clearness` of it.
public float3 absorbed(float3 clearness, float metres, uint mistake)
{
    if (mistake == kNoAbsorption) return 1;
    return pow(max(clearness, 1e-20), 100 * metres);
}
// book-end: absorption
