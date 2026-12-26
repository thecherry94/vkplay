// Answers questions of the program about the scene (base/world_rays.h): what does this ray meet that a body
// would feel? One thread per ray. The program reads the answers when the frame is done.
import raytrace;
import scene_data;

// Both must match base/world_ray.h.
struct WorldRay {
    float3 from;
    float length;               // 0: no question
    float3 direction;
    float unused;
};
struct WorldHit {
    float3 normal;
    float t;                    // to what stays where it is; below 0: nothing
    uint instance;
    float moving_t;             // to what can move, if that is nearer
    uint moving_instance;
    uint looked_at;             // triangles on the way, soft ones too
};
struct Push {
    WorldRay* rays;
    WorldHit* hits;
    uint* soft;                 // one bit per material: a body goes through
    SceneRef scene;
    uint count, mistake;
    uint first_mover;           // instances from this one on can move. What only sways in the wind stands before them: a trunk that gives way by a hand's breadth is a trunk
    uint unused;
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 1)]] RaytracingAccelerationStructure world;

static const uint PANES_ARE_AIR = 588, SOFT_IS_HARD = 589, TREES_COME_ALONG = 549;      // deliberate mistakes

// book-begin: world-ray
[numthreads(64, 1, 1)]
[shader("compute")]
void cs_world_rays(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const WorldRay ray = push.rays[id.x];
    WorldHit hit = {};
    hit.t = hit.moving_t = -1;
    if (ray.length > 0) {
        // Water and solid glass are not asked for: one wades through the one, and the other are bottles. The search
        // stops at every triangle, to look at its material; these rays are short and few.
        const uint kinds = push.mistake == PANES_ARE_AIR ? kSolidThings : kSolidThings | kPanes;
        RayQuery<RAY_FLAG_FORCE_NON_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
        q.TraceRayInline(world, RAY_FLAG_NONE, kinds, make_ray(ray.from, ray.direction, 0, ray.length));
        uint candidates = 0;
        while (q.Proceed()) {
            if (++candidates > MAX_CANDIDATES) {
                q.Abort();
                break;
            }
            if (q.CandidateType() != CANDIDATE_NON_OPAQUE_TRIANGLE) continue;
            const uint instance = q.CandidateInstanceID() + q.CandidateGeometryIndex();
            const uint flags = instance_flags(push.scene, instance), material = material_of(push.scene.instances[instance].material_flags);
            if ((push.soft[material / 32] >> (material % 32) & 1) != 0 && push.mistake != SOFT_IS_HARD) continue;
            if ((flags & kMasked) != 0 && !solid_at(push.scene, instance, q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics())) continue;
            // What can move is only written down: the search goes on to the wall behind it.
            const bool can_move = push.mistake == TREES_COME_ALONG ? (flags & (kMoves | kBends)) != 0 : instance >= push.first_mover;
            if (!can_move) {
                q.CommitNonOpaqueTriangleHit();
            } else if (hit.moving_t < 0 || q.CandidateTriangleRayT() < hit.moving_t) {
                hit.moving_t = q.CandidateTriangleRayT();
                hit.moving_instance = instance;
            }
        }
        if (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
            hit.t = q.CommittedRayT();
            hit.instance = q.CommittedInstanceID() + q.CommittedGeometryIndex();
            StoredInstance* s = push.scene.instances + hit.instance;
            float3 corners[3];
            for (uint i = 0; i < 3; ++i) corners[i] = to_world(s, load_position(push.scene.vertices, s->first_vertex + push.scene.indices[s->first_index + 3 * q.CommittedPrimitiveIndex() + i]));
            const float3 across = cross(corners[1] - corners[0], corners[2] - corners[0]);
            hit.normal = across / sqrt(max(dot(across, across), 1e-36)) * (dot(across, ray.direction) > 0 ? -1 : 1);
            // Found on the way, but behind what the search ended with.
            if (hit.moving_t > hit.t) hit.moving_t = -1;
        }
        hit.looked_at = candidates;
    }
    push.hits[id.x] = hit;
}
// book-end: world-ray
