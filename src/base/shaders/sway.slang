// What the wind does to plants, in every frame before anything reads them (base/sway.h).
// cs_lean: each square of meadow and each tree leans as a whole, by its matrix, where the gust is now. Squares of grass and corn also tremble that way.
// The few trees that stand near are bent as well: bend.slang.
import gust;

// Must match SwayPlace in base/sway.h.
struct SwayPlace {
    float2 place;                   // on the ground, x and z
    float sways, ripples;           // how much it gives way; see lean_at
    float3 up;                      // the second column of its matrix, when there is no wind
    uint parts;                     // so many instances, one for each material of its mesh,
    uint instance, listed;          // from this one on; and its number in the list of the top level
    uint2 unused;
};
// Deliberate mistakes (--set break=N). None changes what memory is read or written.
static const uint kNothingLeant = 530, kOwnClocks = 531, kFeetSlide = 532, kOldTree = 533, kNoDelay = 702, kHangsUpwards = 861, kAllTremble = 940, kTrembleUntold = 941;     // the others are in bend.slang

// Must match LeanPush in base/sway.h. The CPU has checked that every number leads to an object that may move.
struct LeanPush {
    SwayPlace* places;
    float4* instances;              // five rows of four numbers each (StoredInstance); the first three are the matrix
    float4* movement;               // three rows each, from first_moving on
    float4* list;                   // what the top level is built from: four rows each, the first three are the matrix
    Wind wind;
    float clock, clock_before;
    uint count, first_moving;
    uint mistake;
    uint trembles;                  // 0: blades do that by themselves (bend.slang), or there are none
};
[[vk::push_constant]] ConstantBuffer<LeanPush> push;

// book-begin: lean
// Leaning keeps the length: a stalk that goes to the side comes down. What hangs has its axis downwards, and it is its lower end that the wind takes along.
float3 leaning(SwayPlace p, float2 lean)
{
    const float3 to = p.up + float3(lean.x, 0, lean.y) * (push.mistake == kHangsUpwards ? p.up.y : abs(p.up.y));
    return to * sqrt(dot(p.up, p.up) / max(dot(to, to), 1e-12));
}

float2 trembling(SwayPlace p, float clock)
{
    if (push.trembles == 0 || p.ripples <= 0 || p.up.y < 0) return 0;          // trees, washing
    return tremble_at(push.wind, push.mistake == kAllTremble ? float2(0) : p.place, clock, p.ripples);
}

[shader("compute")]
[numthreads(64, 1, 1)]
void cs_lean(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const SwayPlace p = push.places[id.x];
    const float own = push.mistake == kOwnClocks ? 7.3 * frac(0.618034 * id.x) : 0;
    const bool stiff = push.mistake == kNoDelay, hangs = p.up.y < 0;
    const float2 trembles = trembling(p, push.clock + own), trembled = push.mistake == kTrembleUntold ? trembles : trembling(p, push.clock_before + own);
    const float3 now = leaning(p, p.sways * (lean_at(push.wind, p.place, push.clock + own, p.ripples, stiff, hangs) + trembles));
    const float3 before = push.mistake == kNothingLeant ? now : leaning(p, p.sways * (lean_at(push.wind, p.place, push.clock_before + own, p.ripples, stiff, hangs) + trembled));
    const float2 slides = push.mistake == kFeetSlide ? 0.5 * now.xz : float2(0);
    float4* listed = push.list + 4 * p.listed;
    for (uint row = 0; row < 3; ++row) {
        listed[row].y = push.mistake == kOldTree ? before[row] : now[row];
        if (push.mistake == kFeetSlide && row != 1) listed[row].w = p.place[row / 2] + slides[row / 2];
    }
    for (uint part = p.instance; part < p.instance + p.parts; ++part) {
        float4 *object = push.instances + 5 * part, *came = push.movement + 3 * (part - push.first_moving);
        for (uint row = 0; row < 3; ++row) {
            object[row].y = now[row];
            came[row] = float4(0, now[row] - before[row], 0, 0);
            if (push.mistake == kFeetSlide && row != 1) object[row].w = p.place[row / 2] + slides[row / 2];
        }
    }
}
// book-end: lean
