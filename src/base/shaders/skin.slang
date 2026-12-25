// Puts the vertices of deformed meshes where their joints are, in every frame
// before anything reads them. base/skin.cpp does the same in plain C++, and
// checks every number that comes in here.
import octahedral;

// As JointMatrix in base/skin.h.
struct JointMatrix {
    float4 rows[3];
};

// Must match SkinPush in base/skin.h. All `first_...` count what their
// buffers hold; the CPU has followed them to the last word.
struct Push {
    uint* rest;                 // 9 words each: position, normal and tangent, joints, weights
    JointMatrix* joints;
    uint* vertices;             // of the whole model, see scene_data.slang
    float* ways;                // how far each vertex has come since the last frame
    uint count, first_rest, first_vertex, first_attribute;
    uint attribute_words, first_joint, joint_count;
    float side;                 // -1: the joints mirror what hangs on them
    uint first_before;          // not 0: the vertices were left alone in the last frame; its joints begin here
    uint fresh;                 // 1: there is no last frame, nothing has come from anywhere
    uint mistake;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

// Deliberate mistakes (--set break=N). None changes what memory is read or
// written, or how much. The others are in base/moving.h and accel.h.
static const uint kNormalsStay = 161, kWaysForgotten = 162;

// The nearest steps, as pack_directions in base/vertex_pack.cpp makes them, but
// without trying four of them.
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
    return length2 > 1e-36 ? v / sqrt(length2) : otherwise;
}

// The matrix of a vertex: the mean of its joints' matrices.
void blend(uint* from, uint first_joint, out float4 rows[3])
{
    rows = {float4(0), float4(0), float4(0)};
    for (uint i = 0; i < 4; ++i) {
        const uint shift = (i & 1) * 16;
        const uint joint = min((from[5 + i / 2] >> shift) & 0xffff, push.joint_count - 1);
        const float weight = float((from[7 + i / 2] >> shift) & 0xffff) / 65535;
        const JointMatrix m = push.joints[first_joint + joint];
        for (uint row = 0; row < 3; ++row) rows[row] += weight * m.rows[row];
    }
}

float3 moved(float4 rows[3], float3 p)
{
    return float3(dot(rows[0].xyz, p) + rows[0].w, dot(rows[1].xyz, p) + rows[1].w, dot(rows[2].xyz, p) + rows[2].w);
}

// book-begin: skin
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_skin(uint3 id : SV_DispatchThreadID)
{
    const uint number = id.x;
    if (number >= push.count) return;
    uint* from = push.rest + 9 * (push.first_rest + number);

    float4 rows[3];
    blend(from, push.first_joint, rows);
    const float3 rest = asfloat(uint3(from[0], from[1], from[2]));
    const float3 now = moved(rows, rest);

    // What stands there is where the vertex was in the last frame; unless nobody has bent it then.
    uint* place = push.vertices + 3 * (push.first_vertex + number);
    float3 before = asfloat(uint3(place[0], place[1], place[2]));
    if (push.first_before != 0) {
        float4 then[3];
        blend(from, push.first_before, then);
        before = moved(then, rest);
    }
    const float3 way = push.fresh != 0 || push.mistake == kWaysForgotten ? float3(0) : now - before;
    float* way_to = push.ways + 3 * (push.first_rest + number);
    for (uint i = 0; i < 3; ++i) {
        way_to[i] = way[i];
        place[i] = asuint(now[i]);
    }

    // Normals take the cofactors, as rigid objects do (load_instance in
    // scene_data.slang), so a joint that stretches unevenly is right too.
    if (push.mistake == kNormalsStay) return;
    const int n = int(from[3]), t = int(from[4]);
    const float3 normal = oct_decode(float2((n << 16) >> 16, n >> 16) / 32767);
    const float3 tangent = oct_decode(float2(float((t << 16) >> 16) / 32767, float(t >> 17) / 16383));
    const float3 x = rows[0].xyz, y = rows[1].xyz, z = rows[2].xyz;
    const float3 turned = float3(dot(cross(y, z), normal), dot(cross(z, x), normal), dot(cross(x, y), normal)) * push.side;
    const float3 along = float3(dot(x, tangent), dot(y, tangent), dot(z, tangent));
    uint* to = push.vertices + push.first_attribute + push.attribute_words * number;
    to[0] = pack_normal(unit_or(turned, normal));
    to[1] = pack_tangent(unit_or(along, tangent), ((t & 0x10000) != 0) != (push.side < 0));
}
// book-end: skin
