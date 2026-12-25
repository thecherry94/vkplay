// The few meshes that all near plants share, bent vertex by vertex in every frame before anything reads them (base/sway.h): blades tremble, boughs swing,
// leaves turn on their stalks. There is no skeleton. The wind is a field, and each vertex goes where the field at its place takes it: so what touches stays together,
// and nobody has to say which bough a leaf hangs on.
import gust;
import octahedral;

// Deliberate mistakes (--set break=N). None changes what memory is read or written. The others are in sway.slang.
static const uint kNormalsStiff = 534, kNoWaysBent = 535, kTurnsAboutTip = 700, kAllAlike = 701, kLeavesUnlit = 703;

// Must match BendPush in base/sway.h. All `first_...` count what their buffers hold; the CPU has followed them to the last word.
struct Push {
    uint* rest;                     // 5 words each: position, normal and tangent. Of leaves, instead of the tangent: which of its leaf's corners it is
    uint* vertices;                 // of the whole model, see scene_data.slang
    float* ways;                    // how far each vertex has come since the last frame
    uint count, first_rest, first_way, first_vertex, first_attribute, attribute_words;
    float2 wind;                    // seen from the mesh: where it blows to, times how hard; 0 for one that stands in many places
    float gust, strength;           // 0 to 1; the gust as it is now, which leaves and twigs follow
    float height, reach;            // of the mesh; reach 0: it is grass
    float clock;
    uint leaves;                    // 1: each turns on its stalk
    uint fresh, mistake;            // fresh, 1: there is no last frame
    float swing;                    // the gust as boughs feel it, which are slow
};
[[vk::push_constant]] ConstantBuffer<Push> push;

float chance_of(uint x)
{
    x = (x ^ (x >> 16)) * 0x7feb352d;
    x = (x ^ (x >> 15)) * 0x846ca68b;
    return float((x ^ (x >> 16)) & 0xffffff) / 16777216.0;
}
float3 unit_or(float3 v, float3 otherwise)
{
    const float length2 = dot(v, v);
    return length2 > 1e-24 ? v / sqrt(length2) : otherwise;
}
// v turned about an axis (Rodrigues).
float3 about(float3 axis, float angle, float3 v)
{
    const float c = cos(angle), s = sin(angle);
    return v * c + cross(axis, v) * s + axis * dot(axis, v) * (1 - c);
}

// book-begin: bend-field
// How far the point `p` of the resting mesh is taken.
float3 taken(float3 p)
{
    const float t = push.clock;
    if (push.reach <= 0) {          // grass: nothing at the root, more with every centimetre
        const float high = max(p.y, 0), gives = high * high / (high + 0.35);
        const float3 slow = chance3(float3(p.x * 2.1, p.z * 2.1, t * 0.9)), quick = chance3(float3(p.x * 6.5 + 17, p.z * 6.5, t * 2.7));
        const float2 aside = push.strength * (0.13 * slow.xy + 0.05 * quick.xy) * gives;
        return float3(aside.x, -0.5 * dot(aside, aside) / max(high, 0.02), aside.y);
    }
    // A tree: the trunk gives way a little, boughs the more the further out and some time after the gust, twigs at once.
    const float up = saturate(p.y / push.height), out = saturate(length(p.xz) / push.reach), far_out = push.strength * up * out * sqrt(out);
    float3 way = float3(push.wind.x, 0, push.wind.y) * (0.018 * push.height * up * up);
    way += far_out * ((0.08 + 0.42 * push.swing) * chance3(p / 2.9 + float3(0, 0, t * 0.42)) + (0.02 + 0.11 * push.gust) * chance3(p / 1.1 + float3(t * 0.9, 0, 0)));
    return way;
}
// book-end: bend-field

// book-begin: leaf-turns
// A leaf hangs on a thin stalk, and the wind turns it about the end of that stalk: to and fro about its own length, up and down, each leaf in its own time, two to five times a second. `from`: the corner
// at rest. All corners of a leaf stand behind each other, first the end of the stalk, then the tip. Returns where the corner is now; `normal` turns with it.
float3 leaf_turned(uint* from, uint number, float3 rest, inout float3 normal)
{
    const uint corner = from[4];
    uint* first = push.rest + 5 * (number - corner);         // not from - 5 * corner: unsigned, that would be four thousand million words further on
    const float3 stalk = asfloat(uint3(first[0], first[1], first[2])), tip = asfloat(uint3(first[5], first[6], first[7]));
    const float3 along = unit_or(tip - stalk, float3(1, 0, 0)), across = unit_or(cross(along, float3(0.05, 1, 0.02)), float3(0, 0, 1));
    const float4 own = push.mistake == kAllAlike ? float4(0.3) : float4(chance_of(number - corner), chance_of(number - corner + 0x10000000), chance_of(number - corner + 0x20000000), chance_of(number - corner + 0x30000000));
    // Flurries run through the crown. In a calm leaves only stir.
    const float t = push.clock, here = push.gust * saturate(0.75 + 0.75 * chance3(stalk / 1.7 + float3(t * 0.8, 0, t * 0.5)).x), blows = push.strength * (0.10 + 1.05 * here), hertz = 2.0 + 2.6 * own.x;
    const float to_and_fro = sin(6.2831853 * frac(hertz * t + own.y)) + 0.45 * sin(6.2831853 * frac(1.73 * hertz * t + own.z)), up_and_down = sin(6.2831853 * frac(0.61 * hertz * t + own.w));
    const float twist = blows * (0.56 * to_and_fro + 0.5 * (own.w - 0.5)), lift = blows * (0.30 + 0.28 * up_and_down);
    const float3 hangs_on = push.mistake == kTurnsAboutTip ? tip : stalk;
    const float3 turned = about(across, lift, about(along, twist, rest - hangs_on));
    if (push.mistake != kLeavesUnlit) normal = about(across, lift, about(along, twist, normal));
    return hangs_on + turned + taken(stalk);            // the stalk's end goes where its twig goes, to the last bit
}
// book-end: leaf-turns

// As in skin.slang.
uint pack_normal(float3 n)
{
    const int2 p = int2(round(oct_encode(n) * 32767));
    return (uint(p.x) & 0xffff) | (uint(p.y) << 16);
}
uint pack_tangent(float3 t, bool other_side)
{
    const float2 p = oct_encode(t);
    const int x = int(round(p.x * 32767)), y = int(round(p.y * 16383));
    return (uint(x) & 0xffff) | (uint(y * 2 + (other_side ? 1 : 0)) << 16);
}
// book-begin: bend
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_bend(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    uint* from = push.rest + 5 * (push.first_rest + id.x);
    const float3 rest = asfloat(uint3(from[0], from[1], from[2]));
    const int n = int(from[3]);
    float3 normal = oct_decode(float2((n << 16) >> 16, n >> 16) / 32767);
    const float3 now = push.leaves != 0 ? leaf_turned(from, push.first_rest + id.x, rest, normal) : rest + taken(rest);

    // What stands there is where the vertex was in the last frame.
    uint* place = push.vertices + 3 * (push.first_vertex + id.x);
    const float3 before = asfloat(uint3(place[0], place[1], place[2]));
    const float3 way = push.fresh != 0 || push.mistake == kNoWaysBent ? float3(0) : now - before;
    float* way_to = push.ways + 3 * (push.first_way + id.x);
    for (uint i = 0; i < 3; ++i) {
        way_to[i] = way[i];
        place[i] = asuint(now[i]);
    }

    // The surface turns with it. A leaf has turned as a whole; of all else two steps of a centimetre along the surface say how.
    if (push.mistake == kNormalsStiff) return;
    uint* to = push.vertices + push.first_attribute + push.attribute_words * id.x;
    if (push.leaves != 0) {
        to[0] = pack_normal(normal);
        return;
    }
    const int t = int(from[4]);
    const float3 tangent = oct_decode(float2(float((t << 16) >> 16) / 32767, float(t >> 17) / 16383));
    const float3 helper = abs(normal.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0), a = normalize(cross(helper, normal)), b = cross(normal, a);
    const float kStep = 0.01;
    const float3 along_a = a * kStep + taken(rest + a * kStep) - (now - rest), along_b = b * kStep + taken(rest + b * kStep) - (now - rest);
    const float3 along_t = tangent * kStep + dot(tangent, a) * (along_a - a * kStep) + dot(tangent, b) * (along_b - b * kStep);
    to[0] = pack_normal(unit_or(cross(along_a, along_b), normal));
    to[1] = pack_tangent(unit_or(along_t, tangent), (t & 0x10000) != 0);
}
// book-end: bend
