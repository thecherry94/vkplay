// How far a point of a bent mesh has come because the mesh was bent, and not because the object
// has moved: `own`, seen from the mesh, placed as the object stood in the last frame.
module way_within;

import scene_data;

public float3 way_within(StoredMovement movement, Instance instance, float3 own)
{
    const float3x3 stood = float3x3(instance.world[0].xyz - movement.rows[0].xyz, instance.world[1].xyz - movement.rows[1].xyz, instance.world[2].xyz - movement.rows[2].xyz);
    return mul(stood, own);
}
