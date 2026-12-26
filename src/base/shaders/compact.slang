// Triangles as a path wants them: everything about one of them in one piece.
// Written by base/compact_triangles.cpp; both must match.
module compact;

import scene_data;

// book-begin: compact-triangle
// 96 bytes. The bits of numbers, so that whole numbers can sit in the gaps.
public struct CompactTriangle {
    public uint4 uv01;              // texture coordinates of the first and second corner
    public uint4 uv2_density_material;   // of the third; how fine the texture lies (log2); number of the material
    public uint4 corner_n0;         // first corner; normal there
    public uint4 edge1_n1;          // from there to the second
    public uint4 edge2_n2;          // and to the third
    public uint4 tangents;          // at the three corners; w: 0 = in the world, 1 = not placed by its object yet
};
// Where the first triangle of an object that bends would be. There is none: only its vertices know what it looks like now.
public static const uint kNoEntries = 0xffffffff;
// book-end: compact-triangle

// What is needed at one point of it.
public struct CompactPoint {
    public float3 position;
    public float3 across;           // at right angles to the triangle, twice its area long
    public float3 normal, tangent, bitangent;
    public float2 uv;
    public float density;
    public uint material;
};

// book-begin: octahedron
// A direction in 32 bits: the sphere folded onto an octahedron, and that
// unfolded to a square. (Cigolle et al., "A Survey of Efficient
// Representations for Independent Unit Vectors", 2014.)
float3 unfold(float2 e)
{
    float3 d = float3(e, 1 - abs(e.x) - abs(e.y));
    const float below = max(-d.z, 0);
    d.x += d.x >= 0 ? -below : below;
    d.y += d.y >= 0 ? -below : below;
    return normalize(d);
}
// book-end: octahedron

float3 unpack_normal(uint bits)
{
    return unfold((float2(bits & 0xffff, bits >> 16) - 32768) / 32767);     // 32768 is exactly 0
}

// book-begin: place
// Where the object of a triangle is, if that is not worked into it: it moves, or
// there are several who share their triangles.
struct Placement {
    float3x3 linear, normals;   // for directions along a surface, and for those at right angles to it
    float3 origin;
    float side;                 // -1: mirrored
};

Placement placement(StoredInstance* instance)
{
    const StoredInstance s = *instance;
    const float3 x = s.world[0].xyz, y = s.world[1].xyz, z = s.world[2].xyz;
    Placement to;
    to.side = (s.material_flags >> 24 & kMirrored) != 0 ? -1 : 1;
    to.linear = float3x3(x, y, z);
    to.normals = float3x3(cross(y, z) * to.side, cross(z, x) * to.side, cross(x, y) * to.side);
    to.origin = float3(s.world[0].w, s.world[1].w, s.world[2].w);
    return to;
}

void place(inout CompactPoint p, Placement to)
{
    p.position = mul(to.linear, p.position) + to.origin;
    const float before = length(p.across);
    p.across = mul(to.normals, p.across) * to.side;
    p.density += 0.5 * log2(max(before, 1e-20) / max(length(p.across), 1e-20));   // the same picture on a larger triangle is coarser
}
// book-end: place

// The highest bit says on which side the bitangent is.
float3 unpack_tangent(uint bits, out float side)
{
    side = (bits >> 31) != 0 ? -1 : 1;
    return unfold((float2(bits & 0xffff, (bits >> 16) & 0x7fff) - float2(32768, 16384)) / float2(32767, 16383));
}

// `unplaced`: it is brought to where its object is.
public CompactPoint compact_point(CompactTriangle t, float2 bary, bool unplaced, StoredInstance* instance)
{
    const float3 weights = float3(1 - bary.x - bary.y, bary);
    const float3 edge1 = asfloat(t.edge1_n1.xyz), edge2 = asfloat(t.edge2_n2.xyz);
    CompactPoint p;
    p.position = asfloat(t.corner_n0.xyz) + bary.x * edge1 + bary.y * edge2;
    p.across = cross(edge1, edge2);
    p.uv = weights.x * asfloat(t.uv01.xy) + weights.y * asfloat(t.uv01.zw) + weights.z * asfloat(t.uv2_density_material.xy);
    p.density = asfloat(t.uv2_density_material.z);
    p.material = t.uv2_density_material.w;
    const uint3 normals = uint3(t.corner_n0.w, t.edge1_n1.w, t.edge2_n2.w);
    p.normal = 0;
    p.tangent = 0;
    p.bitangent = 0;
    Placement to = {};
    if (unplaced) {
        to = placement(instance);
        place(p, to);
    }
    for (uint i = 0; i < 3; ++i) {
        float side;
        float3 n = unpack_normal(normals[i]), along = unpack_tangent(t.tangents[i], side);
        if (unplaced) {         // each corner before they are blended, see tangent_frame
            n = unit(mul(to.normals, n));
            along = unit(mul(to.linear, along));
            side *= to.side;
        }
        p.normal += weights[i] * n;
        p.tangent += weights[i] * along;
        p.bitangent += weights[i] * side * cross(n, along);
    }
    return p;
}

