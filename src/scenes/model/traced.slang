// The G-buffer by one ray per pixel, instead of drawing every triangle that is in
// view, hidden or not. A triangle over the whole picture, whose pixel shader leaves what
// model.slang would have left there: the same images, the same depth.
import gbuffer;
import model_frame;
import raytrace;
import scene_data;
import visible_surface;
import ways;

// Must match Push in gbuffer_rays.cpp.
struct Push {
    FrameData* frame;
    SceneRef scene;
    WaysRef ways;               // all 0 if nothing can move
    uint kinds;                 // of things a ray stops at: kSolidThings and kClearThings, or panes as well
    uint unused;
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Sampler2D pictures[];
[[vk::binding(0, 1)]] RaytracingAccelerationStructure world;
[[vk::constant_id(0)]] const uint kinds_of_place = 0;      // as in model.slang

// Deliberate mistakes (--set break=N).
static const uint kFinestTexels = 364,      // textures are read as finely as they are, however far away
                  kBacksSeen = 365;         // one-sided things are seen from behind

[shader("vertex")]
float4 vs_whole(uint id : SV_VertexID) : SV_Position
{
    return float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.0, 1.0);
}

// book-begin: slopes
// The rays through the next pixels, right and down, meet the plane of the triangle
// somewhere: from there come the slopes that a rasterizer has from the pixels beside it.
struct OnTriangle {
    float2 uv, uv_x, uv_y;      // the slopes with the bias for pictures that will be enlarged
    float3 at_x, at_y;
    float3 across;              // at right angles to it
    float2 share_x, share_y;    // how the shares of the second and the third corner change
};
OnTriangle on_triangle(ViewRays view, float3 ray, float3 corners[3], float2 uvs[3], float2 bary)     // corners: from the camera
{
    const float3 e1 = corners[1] - corners[0], e2 = corners[2] - corners[0];
    const float2 u1 = uvs[1] - uvs[0], u2 = uvs[2] - uvs[0];
    OnTriangle o;
    o.across = cross(e1, e2);
    o.uv = uvs[0] + bary.x * u1 + bary.y * u2;
    const float plane = dot(o.across, corners[0]), to_shares = 1 / max(dot(o.across, o.across), 1e-36);
    const float3 here = ray * (plane / dot(o.across, ray));
    const float3 right = ray + view.right.xyz * (2.0 / view.size.x), down = ray + view.down.xyz * (2.0 / view.size.y);
    o.at_x = right * (plane / dot(o.across, right)) - here;
    o.at_y = down * (plane / dot(o.across, down)) - here;
    const float finer = push.frame.options.z == kFinestTexels ? 0 : exp2(push.frame.jitter.z);
    o.uv_x = (dot(cross(o.at_x, e2), o.across) * u1 + dot(cross(e1, o.at_x), o.across) * u2) * (to_shares * finer);
    o.uv_y = (dot(cross(o.at_y, e2), o.across) * u1 + dot(cross(e1, o.at_y), o.across) * u2) * (to_shares * finer);
    o.share_x = float2(dot(cross(o.at_x, e2), o.across), dot(cross(e1, o.at_x), o.across)) * to_shares;
    o.share_y = float2(dot(cross(o.at_y, e2), o.across), dot(cross(e1, o.at_y), o.across)) * to_shares;
    return o;
}
// book-end: slopes

// A corner, from the camera. The same sums as in the vertex shader.
float3 corner_at(StoredInstance* object, float3 position) { return to_world(object, position) - push.frame.view.camera.xyz; }

// Whether a thing with holes is solid here, by the texture as fine as this pixel sees it.
bool solid_here(ViewRays view, float3 ray, uint number, uint triangle, float2 bary)
{
    StoredInstance* object = push.scene.instances + number;
    const uint flags = object.material_flags >> 24;
    if ((flags & kMasked) == 0) return true;
    float3 corners[3];
    float2 uvs[3];
    for (uint i = 0; i < 3; ++i) {
        corners[i] = corner_at(object, load_position(push.scene.vertices, object.first_vertex + push.scene.indices[object.first_index + 3 * triangle + i]));
        uvs[i] = load_uv(push.scene, number, 3 * triangle + i);
    }
    const OnTriangle o = on_triangle(view, ray, corners, uvs, bary);
    const Material m = load_material(push.scene.materials + material_of(object.material_flags));
    return m.base_color.a * pictures[NonUniformResourceIndex(m.textures.x)].SampleGrad(o.uv, o.uv_x, o.uv_y).a >= m.params.w;
}

// book-begin: find-visible
// What the rasterizer would leave in this pixel: the nearest thing whose front is
// turned this way, or that has two sides. The hardware skips the backs of whatever
// has one side only. A mesh with parts of both kinds shows it all of them; where that
// matters, the slower search looks once more (raytrace.slang).
Hit find_visible(ViewRays view, float3 ray)
{
    const uint backs = push.frame.options.z == kBacksSeen ? RAY_FLAG_NONE : RAY_FLAG_CULL_BACK_FACING_TRIANGLES;
    Hit hit = {};
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(world, backs, push.kinds, make_ray(view.camera.xyz, ray, view.camera.w, 1e9));
    uint candidates = 0;
    while (q.Proceed()) {
        if (++candidates > MAX_CANDIDATES) {
            q.Abort();
            return hit;
        }
        if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE &&
            solid_here(view, ray, q.CandidateInstanceID() + q.CandidateGeometryIndex(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics())) {
            q.CommitNonOpaqueTriangleHit();
        }
    }
    if (q.CommittedStatus() != COMMITTED_TRIANGLE_HIT) return hit;
    hit.found = true;
    hit.instance = q.CommittedInstanceID() + q.CommittedGeometryIndex();
    hit.triangle = q.CommittedPrimitiveIndex();
    hit.bary = q.CommittedTriangleBarycentrics();
    hit.t = q.CommittedRayT();
    hit.front = q.CommittedTriangleFrontFace();
    if (!hit.front && (instance_flags(push.scene, hit.instance) & kDoubleSided) == 0 && backs != RAY_FLAG_NONE) {
        bool gave_up;
        hit = trace_drawn(world, push.scene, view.camera.xyz, ray, view.camera.w, 1e9, gave_up, push.kinds);
    }
    return hit;
}
// book-end: find-visible

// book-begin: traced
// The view ray is as long as one step along the viewing direction. So the way to
// the hit, counted in such rays, is what the depth buffer holds the inverse of.
GBufferTargets traced(float4 at, bool rained, out float depth, out Hit hit)
{
    const ViewRays view = push.frame.view;
    const float3 ray = view_ray(uint2(at.xy), view);
    hit = find_visible(view, ray);
    depth = hit.found ? view.camera.w / hit.t : 0;      // 0: the sky, which sky_motion.slang draws
    // Where nothing was found, all that follows is done with the first object, and nobody
    // reads it. A second way out would cost more than it saves: 32 pixels wait for each other.
    StoredInstance* object = push.scene.instances + hit.instance;
    const Instance instance = load_instance(object);
    const float3 weights = float3(1 - hit.bary.x - hit.bary.y, hit.bary);
    float3 corners[3], normals[3];
    float2 uvs[3];
    Seen p = {};
    for (uint i = 0; i < 3; ++i) {
        const Vertex v = load_corner(push.scene, instance, 3 * hit.triangle + i);
        const TangentFrame f = tangent_frame(instance, v);
        corners[i] = corner_at(object, v.position_u.xyz);
        uvs[i] = float2(v.position_u.w, v.normal_v.w);
        normals[i] = f.normal;
        p.normal += weights[i] * f.normal;
        p.tangent += weights[i] * f.tangent;
        p.bitangent += weights[i] * f.bitangent;
    }
    const OnTriangle o = on_triangle(view, ray, corners, uvs, hit.bary);
    p.from_camera = ray * hit.t;
    p.uv = o.uv;
    p.front = hit.front;
    p.uv_x = o.uv_x;
    p.uv_y = o.uv_y;
    p.at_x = o.at_x;
    p.at_y = o.at_y;
    p.n_x = o.share_x.x * (normals[1] - normals[0]) + o.share_x.y * (normals[2] - normals[0]);
    p.n_y = o.share_y.x * (normals[1] - normals[0]) + o.share_y.y * (normals[2] - normals[0]);
    const float length2 = dot(o.across, o.across);
    p.plane = length2 > 0 ? o.across * ((dot(o.across, ray) > 0 ? -1 : 1) / sqrt(length2)) : -normalize(ray);

    // One read in a loop instead of six in a row: pixels side by side may show different
    // materials, and Mesa's driver for the processor (26.3) crashes at the second such read in a pixel shader.
    const Material m = load_material(push.scene.materials + instance.geometry.z);
    const bool wet = rained && push.frame.rain.wet > 0;
    const uint numbers[6] = {m.textures.x, m.textures.y, m.textures.z, m.textures.w, m.more.x, m.textures.y};
    const float around = wet ? exp2(level_around(p, m) - ((m.more.y >> 8) & 0xff) / 16.0) : 0;     // as wide as a texel of that level
    float4 read[6];
    [loop]
    for (uint i = 0; i < (wet ? 6 : 5); ++i) {
        const float2 uv_x = i == 5 ? float2(around, 0) : p.uv_x, uv_y = i == 5 ? float2(0, around) : p.uv_y;
        read[i] = pictures[NonUniformResourceIndex(numbers[i])].SampleGrad(p.uv, uv_x, uv_y);
    }
    const Texels t = {read[0], read[1], read[2], read[3], read[4], wet ? read[5].g : 0};
    const bool moves = (instance.geometry.w & (kMoves | kBends)) != 0;
    return visible_surface(push.frame, object, hit.instance, m, p, t, moves, moves && hit.found ? way_of(hit, push.scene, push.ways) : float3(0), rained, (kinds_of_place & 1) != 0, (kinds_of_place & 2) != 0);
}
// book-end: traced

// Dry and wet apart: the mere presence of the code for wet ground takes 0.08 ms of 0.35.
[shader("fragment")]
GBufferTargets fs_traced(float4 at : SV_Position, out float depth : SV_Depth)
{
    Hit hit;
    return traced(at, false, depth, hit);
}
[shader("fragment")]
GBufferTargets fs_traced_wet(float4 at : SV_Position, out float depth : SV_Depth)
{
    Hit hit;
    return traced(at, true, depth, hit);
}

// Where things can move there is one image more, see model.slang.
struct MovingTargets {
    GBufferTargets o;
    float4 moved : SV_Target6;
};
MovingTargets traced_moving(float4 at, bool rained, out float depth)
{
    MovingTargets o;
    Hit hit;
    o.o = traced(at, rained, depth, hit);
    const bool moves = hit.found && (instance_flags(push.scene, hit.instance) & (kMoves | kBends)) != 0;
    o.moved = moves ? float4(way_of(hit, push.scene, push.ways), 1) : float4(0);
    return o;
}
[shader("fragment")]
MovingTargets fs_traced_moving(float4 at : SV_Position, out float depth : SV_Depth) { return traced_moving(at, false, depth); }
[shader("fragment")]
MovingTargets fs_traced_moving_wet(float4 at : SV_Position, out float depth : SV_Depth) { return traced_moving(at, true, depth); }
