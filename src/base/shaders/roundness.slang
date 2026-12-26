// A coarse mesh stands for a smooth surface: the normals at its corners say so, and brightness follows them. A ray does not. It leaves from the
// flat triangle, and where the sun grazes that, whole triangles lie in their own shadow while the ones beside them are lit. Here: how far the
// smooth surface lies above the triangle, so that a ray to the sun can start from there. Only to the sun: other light comes from so many sides that
// nobody sees the edges, and lifting all rays does harm (book, "Round things from few triangles"). Which meshes are coarse is found out when they
// are loaded (base/roundness.h); base/reference has the same in double precision.
module roundness;

import gbuffer;
import scene_data;
import sun_ray;         // leaving_offset
import surface_mark;

// Deliberate mistakes (--set break=N).
static const uint kNothingRound = 780,      // as if all things were what their triangles are
                  kAlwaysLifted = 781,      // however high the sun stands above the triangle
                  kEdgesToo = 782,          // and also at edges that somebody has shaded round
                  kParabolaAlone = 783,     // where a surface bends two ways it is not lifted
                  kNormalsNotTurned = 784,  // corner normals as they are in the mesh, however the object stands
                  kLeaningIsRound = 785;    // also a flat sheet whose normals all lean the same way

// book-begin: rise
// corners from the place in question, normals and the triangle's own (`plane`) on the side of whoever looks. In metres.
//
// The surface touches a plane at each corner, and where it curves away from the viewer it lies below all three: the lowest of them is a limit from above.
// If it curves the other way at a corner, the plane there is first moved up until the other two corners are below it. And at least half of the
// parabola through the three normals: near a corner the limit alone would be nothing. But never more than the normals differ from corner to corner: a
// sheet whose normals all lean the same way is flat. (Mikhail Matrosov's formula in Cycles, after Johannes Hanika,
// "Hacking the Shadow Terminator", 2021. That half is the smooth surface itself, if it is one.)
public float rise_of(float3 corners[3], float3 normals[3], float3 plane, uint mistake)
{
    const float3 across = cross(corners[1] - corners[0], corners[2] - corners[0]);
    const float size = dot(across, plane);
    if (!(abs(size) > 0)) return 0;
    float lowest = 1e30, parabola = 0, upright = 1, spread = 0;
    for (uint i = 0; i < 3; ++i) {
        const float3 here = corners[i], next = corners[(i + 1) % 3], last = corners[(i + 2) % 3], n = normals[i];
        const float touches = dot(here, n), up = max(max(dot(next - here, n), dot(last - here, n)), 0);
        lowest = min(lowest, max(touches + up, 0));
        parabola += dot(cross(next, last), plane) / size * touches;     // the share of this corner at the place
        upright = min(upright, dot(n, plane));
        spread = max(spread, length(next - here) * length(normals[(i + 1) % 3] - n));
    }
    // A corner that leans by 45 degrees and more is no roundness but an edge. Between 35 and 45 one becomes the other.
    const float round = mistake == kEdgesToo ? 1 : saturate((upright - 0.707) / 0.112);
    const float height = mistake == kParabolaAlone ? 0.5 * parabola : max(lowest, 0.5 * parabola);
    return max(mistake == kLeaningIsRound ? height : min(height, 0.5 * spread), 0) * round;
}
// book-end: rise

// The corners of a triangle of the scene, seen from `from`, and the normals there, in the pose of this frame. The one place that knows where they lie.
struct Corners {
    float3 at[3], normals[3];
};
Corners corners_of(SceneRef scene, uint number, uint triangle, float3 from, uint mistake)
{
    const Instance instance = load_instance(scene.instances + number);
    Corners c;
    for (uint i = 0; i < 3; ++i) {
        const Vertex v = load_corner(scene, instance, 3 * triangle + i);
        c.at[i] = to_world(scene.instances + number, v.position_u.xyz) - from;
        c.normals[i] = mistake == kNormalsNotTurned ? v.normal_v.xyz : tangent_frame(instance, v).normal;
    }
    return c;
}

// At a place on a triangle, whose own normal is `plane`. 0 for a mesh that is not coarse, and for what is too little to be told from nothing.
public float rise_at(SceneRef scene, uint number, uint triangle, float3 place, float3 plane, float3 seen_from, uint mistake)
{
    if (!is_coarse(scene, number) || mistake == kNothingRound) return 0;
    Corners c = corners_of(scene, number, triangle, place, mistake);
    if (dot(c.normals[0] + c.normals[1] + c.normals[2], plane) < 0) {       // seen from behind
        for (uint i = 0; i < 3; ++i) c.normals[i] = -c.normals[i];
    }
    const float rise = rise_of(c.at, c.normals, plane, mistake);
    return rise > leaving_offset(place, seen_from) ? rise : 0;
}

// book-begin: towards-sun
// Whether anybody has to ask: only where the sun grazes the triangle, up to 30 degrees above it, or stands behind it while the smooth surface, which
// leans by no more than 45 degrees, still faces it. n: as the surface is shaded.
public bool sun_grazes(float3 plane, float3 n, float3 to_sun, uint mistake)
{
    const float height = dot(plane, to_sun);
    return (height < 0.5 || mistake == kAlwaysLifted) && height > -0.71 && dot(n, to_sun) > 0;
}
// And how much of the rise the ray needs: all of it up to 14 degrees, then less and less, so that no edge appears where it ends.
public float rise_towards(float rise, float3 plane, float3 to_sun, uint mistake)
{
    return mistake == kAlwaysLifted ? rise : rise * saturate(2 - 4 * dot(plane, to_sun));
}
// The same for a pixel of the G-buffer, whose mark says how far the smooth surface lies above.
public float lifted_for_sun(GSurface g, SurfaceMark mark, float3 to_sun, uint mistake)
{
    if (mark.kind != kRisen || !sun_grazes(g.geometric_normal, g.surface.n, to_sun, mistake)) return 0;
    return rise_towards(mark.rise, g.geometric_normal, to_sun, mistake);
}
// book-end: towards-sun
