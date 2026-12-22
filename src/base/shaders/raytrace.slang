// Tracing rays through a scene built by base/accel.h. Usable from any
// shader stage. Whoever imports this binds the texture table as set 0.
module raytrace;

import scene_data;

[[vk::binding(0, 0)]] Sampler2D textures[];

// The buffers of a Model.
public struct SceneRef {
    public Vertex* vertices;
    public uint* indices;
    public Instance* instances;
    public Material* materials;
};

public struct Hit {
    public bool found;
    public uint instance;     // number in SceneRef::instances
    public uint triangle;     // counted within that instance
    public float2 bary;       // weights of the triangle's second and third corner
    public float t;
    public bool front;        // seen from the side the mesh's winding (counter-clockwise) faces
};

// book-begin: alpha-test
// Whether a masked part is solid at this point of a triangle. There are no
// neighbouring pixels to derive a mip level from, so it is given: the finest.
public bool solid_at(SceneRef data, uint instance, uint triangle, float2 bary)
{
    const uint4 geometry = data.instances[instance].geometry;
    const uint first = geometry.x + 3 * triangle;
    const float3 weights = float3(1 - bary.x - bary.y, bary.x, bary.y);
    float2 uv = 0;
    for (uint i = 0; i < 3; ++i) {
        const Vertex v = data.vertices[geometry.y + data.indices[first + i]];
        uv += weights[i] * float2(v.position_u.w, v.normal_v.w);
    }
    const Material m = data.materials[geometry.z];
    // Rays traced side by side may hit different materials.
    const float alpha = textures[NonUniformResourceIndex(m.textures.x)].SampleLevel(uv, 0).a;
    return m.base_color.a * alpha >= m.params.w;
}
// book-end: alpha-test

RayDesc make_ray(float3 origin, float3 direction, float t_min, float t_max)
{
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = t_min;
    ray.TMax = t_max;
    return ray;
}

// A texture's colour where a ray hit, at full resolution.
public float4 sample_finest(uint number, float2 uv)
{
    return textures[NonUniformResourceIndex(number)].SampleLevel(uv, 0);
}
// Averaged over a wider area: `level` is the mip level, 0 the finest.
public float4 sample_level(uint number, float2 uv, float level)
{
    return textures[NonUniformResourceIndex(number)].SampleLevel(uv, level);
}

// How often one ray may stop at masked parts. Far more than a real scene
// needs; it keeps a mistake from occupying the GPU until the system resets
// the driver. It cannot bound the search among opaque triangles, which
// happens inside the hardware.
public static const uint MAX_CANDIDATES = 4096;

// book-begin: trace
// Is there anything between t_min and t_max? Stops at the first thing found.
// gave_up: MAX_CANDIDATES was reached, and the answer is "blocked".
public bool ray_blocked_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                float t_min, float t_max, out bool gave_up)
{
    gave_up = false;
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, 0xff, make_ray(origin, direction, t_min, t_max));
    // Only masked parts stop here to ask; opaque ones are settled by the hardware.
    uint candidates = 0;
    while (q.Proceed()) {
        if (++candidates > MAX_CANDIDATES) {
            gave_up = true;
            q.Abort();
            return true;
        }
        if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE &&
            solid_at(data, q.CandidateInstanceID() + q.CandidateGeometryIndex(), q.CandidatePrimitiveIndex(),
                     q.CandidateTriangleBarycentrics())) {
            q.CommitNonOpaqueTriangleHit();
        }
    }
    return q.CommittedStatus() != COMMITTED_NOTHING;
}

// The nearest hit between t_min and t_max. gave_up: MAX_CANDIDATES was
// reached, and the answer is "nothing found".
public Hit trace_closest_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                 float t_min, float t_max, out bool gave_up)
{
    gave_up = false;
    Hit hit = {};
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, 0xff, make_ray(origin, direction, t_min, t_max));
    // Only masked parts stop here to ask; opaque ones are settled by the hardware.
    uint candidates = 0;
    while (q.Proceed()) {
        if (++candidates > MAX_CANDIDATES) {
            gave_up = true;
            q.Abort();
            return hit;
        }
        if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE &&
            solid_at(data, q.CandidateInstanceID() + q.CandidateGeometryIndex(), q.CandidatePrimitiveIndex(),
                     q.CandidateTriangleBarycentrics())) {
            q.CommitNonOpaqueTriangleHit();
        }
    }
    if (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        hit.found = true;
        hit.instance = q.CommittedInstanceID() + q.CommittedGeometryIndex();
        hit.triangle = q.CommittedPrimitiveIndex();
        hit.bary = q.CommittedTriangleBarycentrics();
        hit.t = q.CommittedRayT();
        hit.front = q.CommittedTriangleFrontFace();
    }
    return hit;
}
// book-end: trace

public bool ray_blocked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                        float t_min, float t_max)
{
    bool gave_up;
    return ray_blocked_checked(scene, data, origin, direction, t_min, t_max, gave_up);
}

public Hit trace_closest(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                         float t_min, float t_max)
{
    bool gave_up;
    return trace_closest_checked(scene, data, origin, direction, t_min, t_max, gave_up);
}

// The nearest thing the rasterizer would draw: like trace_closest, but the
// backs of one-sided parts are not there. Decided during the search, because
// models contain triangles twice, front to back in the same place, and after
// a hit on the back one the front one could not be found any more.
public Hit trace_drawn(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                       float t_min, float t_max)
{
    Hit hit = {};
    RayQuery<RAY_FLAG_FORCE_NON_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, 0xff, make_ray(origin, direction, t_min, t_max));
    uint candidates = 0;
    while (q.Proceed()) {
        if (++candidates > MAX_CANDIDATES) {
            q.Abort();
            return hit;
        }
        if (q.CandidateType() != CANDIDATE_NON_OPAQUE_TRIANGLE) continue;
        const uint instance = q.CandidateInstanceID() + q.CandidateGeometryIndex();
        const uint flags = data.instances[instance].geometry.w;   // 1 masked, 2 double-sided
        if (!q.CandidateTriangleFrontFace() && (flags & 2) == 0) continue;
        if ((flags & 1) != 0 && !solid_at(data, instance, q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics())) continue;
        q.CommitNonOpaqueTriangleHit();
    }
    if (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        hit.found = true;
        hit.instance = q.CommittedInstanceID() + q.CommittedGeometryIndex();
        hit.triangle = q.CommittedPrimitiveIndex();
        hit.bary = q.CommittedTriangleBarycentrics();
        hit.t = q.CommittedRayT();
        hit.front = q.CommittedTriangleFrontFace();
    }
    return hit;
}
