// The few meshes that all near plants share, bent vertex by vertex in every frame before anything reads them (base/sway.h): blades tremble, boughs swing,
// leaves flutter. There is no skeleton. The wind is a field, and each vertex goes where the field at its place takes it: so what touches stays together,
// and nobody has to say which bough a leaf hangs on.
import gust;
import octahedral;

// Deliberate mistakes (--set break=N). None changes what memory is read or written. The others are in sway.slang.
static const uint kNormalsStiff = 534, kNoWaysBent = 535;

// Must match BendPush in base/sway.h. All `first_...` count what their buffers hold; the CPU has followed them to the last word.
struct Push {
    uint* rest;                     // 5 words each: position, normal and tangent
    uint* vertices;                 // of the whole model, see scene_data.slang
    float* ways;                    // how far each vertex has come since the last frame
    uint count, first_rest, first_way, first_vertex, first_attribute, attribute_words;
    float2 wind;                    // seen from the mesh: where it blows to, times how hard; 0 for one that stands in many places
    float gust, strength;           // 0 to 1
    float height, reach;            // of the mesh; reach 0: it is grass
    float clock;
    uint leaves;                    // 1: they flutter as well
    uint fresh, mistake;            // fresh, 1: there is no last frame
};
[[vk::push_constant]] ConstantBuffer<Push> push;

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
    // A tree: the trunk gives way a little, boughs the more the further out, and leaves by themselves.
    const float up = saturate(p.y / push.height), out = saturate(length(p.xz) / push.reach), blows = push.strength * (0.2 + 1.1 * push.gust);
    float3 way = float3(push.wind.x, 0, push.wind.y) * (0.018 * push.height * up * up);
    way += blows * up * out * sqrt(out) * (0.30 * chance3(p / 2.9 + float3(0, 0, t * 0.42)) + 0.10 * chance3(p / 1.1 + float3(t * 0.9, 0, 0)));
    // Leaves flutter where their twig does not: no further than their stalk is long, but in a pattern as fine as a leaf, so that they turn.
    if (push.leaves != 0) way += blows * 0.010 * chance3(p * 13 + float3(t * 2.9, t * 1.7, 0));
    return way;
}
// book-end: bend-field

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
float3 unit_or(float3 v, float3 otherwise)
{
    const float length2 = dot(v, v);
    return length2 > 1e-24 ? v / sqrt(length2) : otherwise;
}

// book-begin: bend
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_bend(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    uint* from = push.rest + 5 * (push.first_rest + id.x);
    const float3 rest = asfloat(uint3(from[0], from[1], from[2])), now = rest + taken(rest);

    // What stands there is where the vertex was in the last frame.
    uint* place = push.vertices + 3 * (push.first_vertex + id.x);
    const float3 before = asfloat(uint3(place[0], place[1], place[2]));
    const float3 way = push.fresh != 0 || push.mistake == kNoWaysBent ? float3(0) : now - before;
    float* way_to = push.ways + 3 * (push.first_way + id.x);
    for (uint i = 0; i < 3; ++i) {
        way_to[i] = way[i];
        place[i] = asuint(now[i]);
    }

    // The surface turns with it. Two steps of a centimetre along it say how.
    if (push.mistake == kNormalsStiff) return;
    const int n = int(from[3]), t = int(from[4]);
    const float3 normal = oct_decode(float2((n << 16) >> 16, n >> 16) / 32767);
    const float3 tangent = oct_decode(float2(float((t << 16) >> 16) / 32767, float(t >> 17) / 16383));
    const float3 helper = abs(normal.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0), a = normalize(cross(helper, normal)), b = cross(normal, a);
    const float kStep = 0.01;
    const float3 along_a = a * kStep + taken(rest + a * kStep) - (now - rest), along_b = b * kStep + taken(rest + b * kStep) - (now - rest);
    const float3 along_t = tangent * kStep + dot(tangent, a) * (along_a - a * kStep) + dot(tangent, b) * (along_b - b * kStep);
    uint* to = push.vertices + push.first_attribute + push.attribute_words * id.x;
    to[0] = pack_normal(unit_or(cross(along_a, along_b), normal));
    to[1] = pack_tangent(unit_or(along_t, tangent), (t & 0x10000) != 0);
}
// book-end: bend
