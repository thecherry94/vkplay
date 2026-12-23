// How far something that a ray has hit has come by itself since the last
// frame: for things that are not seen directly, but in a mirror. (Of what is
// seen directly the rasterizer knows it, model.slang.)
module ways;

import raytrace;
import scene_data;

// Must match WaysRef in base/moving.h.
public struct WaysRef {
    public StoredMovement* movement;    // of the instances from first_moving on
    public float* bent;                 // the way of every deformed vertex, three numbers each
    public uint* first_way;             // where in `bent` those of an instance begin, from first_deformed on
    public uint first_moving, first_deformed;
    public uint first_traveller, unused;    // instances from this one on leave their place, the others only sway or turn there
};

// book-begin: way-of
// In metres, and 0 for what cannot move. A point inside a triangle has come as
// far as the weighted mean of its corners.
public float3 way_of(Hit hit, SceneRef scene, WaysRef ways)
{
    if (hit.instance < ways.first_moving) return 0;
    const Instance instance = load_instance(scene.instances + hit.instance);
    const float3 weights = float3(1 - hit.bary.x - hit.bary.y, hit.bary);
    float3 mean = 0;
    const bool deformed = hit.instance >= ways.first_deformed;
    for (uint i = 0; i < 3; ++i) {
        if (deformed) {
            const uint number = scene.indices[instance.geometry.x + 3 * hit.triangle + i];
            float* way = ways.bent + 3 * (ways.first_way[hit.instance - ways.first_deformed] + number);
            mean += weights[i] * float3(way[0], way[1], way[2]);
        } else {
            mean += weights[i] * load_corner(scene, instance, 3 * hit.triangle + i).position_u.xyz;
        }
    }
    return deformed ? mean : way_come(ways.movement + (hit.instance - ways.first_moving), mean);
}
// book-end: way-of
