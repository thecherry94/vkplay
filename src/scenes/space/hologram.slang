// A ship for the displays, first half (holo_shown.h): its own triangles, seen by an eye that is infinitely far away, as the way each surface faces and how near it is. hologram_lines.slang makes lines of it.
import scene_data;

// Must match DrawPush in holo_shown.cpp.
struct Push {
    float4 rows[3];           // from the mesh to the eye: x right, y up, z towards it, each from -1 to 1 within the ball around the ship
    uint* vertices;           // of the whole model
    uint first_vertex;
    float fit;                // the ball takes this share of the square
};
[[vk::push_constant]] ConstantBuffer<Push> push;

struct VsOut {
    float4 position : SV_Position;
    float3 seen : POSITION0;
};

[shader("vertex")]
VsOut vs_main(uint id : SV_VertexID)
{
    const float4 p = float4(load_position(push.vertices, push.first_vertex + id), 1);
    VsOut o;
    o.seen = float3(dot(push.rows[0], p), dot(push.rows[1], p), dot(push.rows[2], p));
    o.position = float4(push.fit * o.seen.x, -push.fit * o.seen.y, 0.5 + 0.49 * o.seen.z, 1);      // nearer is greater, as everywhere
    return o;
}

// book-begin: flat-normal
// The triangle's own normal, out of two steps along it. What one sees faces the eye, so its z is positive, and x and y say all.
[shader("fragment")]
float2 fs_main(VsOut i) : SV_Target
{
    const float3 n = cross(ddx(i.seen), ddy(i.seen));
    const float long2 = dot(n, n);
    return long2 > 0 ? n.xy * ((n.z < 0 ? -1 : 1) / sqrt(long2)) : float2(0);
}
// book-end: flat-normal
