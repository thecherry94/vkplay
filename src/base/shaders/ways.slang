// How far something that a ray has hit has come by itself since the last
// frame: for things that are not seen directly, but in a mirror. (Of what is
// seen directly the rasterizer knows it, model.slang.)
module ways;

import raytrace;
import scene_data;
import way_within;

// Must match WaysRef in base/moving.h.
public struct WaysRef {
    public StoredMovement* movement;    // of the instances from first_moving on
    public float* bent;                 // the way of every bent vertex, three numbers each, seen from its mesh
    public uint* first_way;             // where in `bent` those of an instance begin, from first_moving on; the upper five bits: its hand, 0 = bent in every frame
    public uint first_moving;           // instances from this one on sway or move
    public uint first_traveller;        // and those from this one on leave their place, the others only sway or turn there
    public uint turns;                  // which hands the wind has bent in this frame, a bit for each (wind_hands in base/sway.h)
    public uint unused;
};

// book-begin: way-of
// In metres, and 0 for what cannot move. A point inside a triangle has come as
// far as the weighted mean of its corners. What is bent has two ways: that of the object, and its own within it, placed as the
// object stood in the last frame.
public float3 way_of(Hit hit, SceneRef scene, WaysRef ways)
{
    if (hit.instance < ways.first_moving) return 0;
    const uint number = hit.instance - ways.first_moving;
    const Instance instance = load_instance(scene.instances + hit.instance);
    const float3 weights = float3(1 - hit.bary.x - hit.bary.y, hit.bary);
    const bool bends = (instance.geometry.w & kBends) != 0;
    const uint word = bends ? ways.first_way[number] : 0, first = word & 0x7ffffff, hand = word >> 27;
    const bool bent = bends && (hand == 0 || (ways.turns >> hand & 1) != 0);     // else it is as it was in the last frame
    float3 point = 0, own = 0;
    for (uint i = 0; i < 3; ++i) {
        point += weights[i] * load_corner(scene, instance, 3 * hit.triangle + i).position_u.xyz;
        if (!bent) continue;
        float* way = ways.bent + 3 * (first + scene.indices[instance.geometry.x + 3 * hit.triangle + i]);
        own += weights[i] * float3(way[0], way[1], way[2]);
    }
    const float3 came = way_come(ways.movement + number, point);
    return bent ? came + way_within(ways.movement[number], instance, own) : came;
}
// book-end: way-of
