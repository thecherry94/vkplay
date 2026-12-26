// What a lake looks like in one pixel: a surface that is level on the whole, and full of waves (wind_waves.slang). Close by one sees each of them; further out
// a pixel covers many, and what is left of them is that the water mirrors in many directions at once. Both come out of the same few lines, since the maps
// of the waves tell for any piece of water how it leans on the whole and how much the slopes in it differ.
// Shared by the pass that lights the water (lake_paths.slang) and the one that lays the finest waves over the finished picture (lake_after.slang).
module lake;

import clear;
import environment;
import gbuffer;
import motion;
import water;

// Must match LakeFrame in base/lake.cpp.
public struct LakeFrame {
    public float4 shore;            // the panorama in use: xy: x and z of where it was taken, z: 1 = there is one, w: it shows what is so far away, metres, and further
    public float4 next_shore;       // and the one that is being made
    public uint4 turn;              // x: which of its columns are looked at now, y: every how many-th; z: number of the frame; w: deliberate mistake
    public float4 depths;           // the map of depths: x, z of its corner, 1 / its size in metres; all 0: there is none
    public float4 edge;             // the map of the shore, finer: likewise
    public float4 more;             // x: 1 = the guides of Ray Reconstruction are wanted; y: so many pixels wide is what the network is shown of the waves
    public Water* water;
    public MotionCamera* motion;
};
[[vk::binding(30, 1)]] Texture2D<float4> wave_maps[2];              // base/wind_waves.h
[[vk::binding(31, 1)]] SamplerState along_waves;                    // repeats, 16 times anisotropic
[[vk::binding(32, 1)]] Texture2D<float4> far_shore;                 // rgb: light of the land, times a; a: how much of the texel is land and not sky
[[vk::binding(33, 1)]] Texture2D<float> far_away;                   // metres to it along the ground, 0: sky
[[vk::binding(34, 1)]] SamplerState between_texels;                 // linear, the edge goes on
[[vk::binding(35, 1)]] Texture2D<float4> depth_map;                 // r: 0 to 1 for 0 to DEEPEST metres
[[vk::binding(45, 1)]] Texture2D<float4> around;                    // lake_around.slang: sky and shore together, with coarser levels
[[vk::binding(46, 1)]] SamplerState far_and_wide;                   // repeats sideways, 16 times anisotropic
[[vk::binding(49, 1)]] Texture2D<float4> edge_map;                  // r: 0 to 1 for EDGE_LOWEST to EDGE_HIGHEST metres above the water; gb: which way it rises, 0.5 = 0
[[vk::binding(36, 1)]] public ConstantBuffer<LakeFrame, ScalarDataLayout> the_lake;

public static const float DEEPEST = 12.75;
public static const uint2 SHORE_SIZE = uint2(1024, 128);            // kFarShoreSize in base/lake.h
public static const float SHORE_RISES = 0.5236;                     // the panorama ends 30 degrees above the horizon

// Everything about the waves is told along the wind and across: there the slopes along and those across have nothing to do with each other.
public float3 to_wind(float2 wind, float3 d) { return float3(dot(d.xz, wind), d.y, wind.x * d.z - wind.y * d.x); }
public float3 from_wind(float2 wind, float3 d) { return float3(wind.x * d.x - wind.y * d.z, d.y, wind.y * d.x + wind.x * d.z); }

// book-begin: surf-seen
static const float EDGE_LOWEST = -0.51, EDGE_HIGHEST = 0.1275;
// Adds the waves that reach the shore. The shallower, the higher and the shorter: Green's law, until they are too steep to stand.
void add_surf(Water* w, float2 at, float across, inout WavesSeen s)
{
    const float2 place = (at - the_lake.edge.xy) * the_lake.edge.zw;
    if (!(w.surf.y > 0) || !all(place > 0) || !all(place < 1)) return;
    const float4 there = edge_map.SampleLevel(between_texels, place, 0);
    const float deep = -lerp(EDGE_LOWEST, EDGE_HIGHEST, there.r);
    if (deep <= 0.002 || deep > 0.45) return;
    const float per_metre = SURF_BEAT / sqrt(GRAVITY * deep), high = min(surf_height(w, at) * sqrt(sqrt(0.3 / deep)), 0.4 * deep) * smoothstep(0.45, 0.2, deep);
    const float phase = surf_phase(w, at, deep), steep = high * per_metre;
    // What a pixel covers more than one of is no slope any more.
    const float left = exp(-0.125 * across * per_metre * across * per_metre);
    const float2 wind = w.wind.xy, rises = there.gb * 2 - 1, up = float2(dot(rises, wind), wind.x * rises.y - wind.y * rises.x);
    s.mean += up * (steep * left * (cos(phase) + 0.35 * cos(2 * phase)));          // with a sharp crest
    s.lost += up * up * (0.5 * steep * steep * (1 - left * left));
}
// book-end: surf-seen

// book-begin: waves-seen
public struct WavesSeen {
    public float2 mean, lost;               // slope of the whole piece, and variance of the slopes in it
};
// Of the piece of water that a pixel covers: v: towards the viewer, wide: metres across at that distance. It is long in the direction of view.
// columns: so many pixels side by side.
public WavesSeen waves_seen(Water* w, float2 at, float3 v, float wide, float columns = 1)
{
    const float2 wind = w.wind.xy, along = v.xz / max(length(v.xz), 1e-5);
    const float3 p = to_wind(wind, float3(at.x, 0, at.y)), a = to_wind(wind, float3(along.x, 0, along.y));
    const float2 ahead = float2(a.x, a.z) * (wide / max(v.y, 1e-3)), across = float2(-a.z, a.x) * (wide * columns);
    WavesSeen s = {float2(0), float2(w.lake.y)};
    for (uint i = 0; i < 2; ++i) {
        const float per_metre = i == 0 ? w.wind.z : w.wind.w;
        const float4 m = wave_maps[i].SampleGrad(along_waves, float2(p.x, p.z) * per_metre, ahead * per_metre, across * per_metre);
        s.mean += m.xy;
        s.lost += max(m.zw - m.xy * m.xy, 0);
    }
    const float much = breeze(w, at, wide / max(v.y, 1e-3));
    s.mean *= much;
    s.lost *= much * much;
    add_surf(w, at, wide / max(v.y, 0.05), s);
    return s;
}
// book-end: waves-seen

// book-begin: far-shore
// What stands on the other side, or the sky above it, for a ray that leaves the water at `from`. The land comes from a panorama, taken from close to the viewer. It knows how far away each
// thing is, so the ray is followed until it is as far from that place as the thing in its direction: twice is enough.
float2 on_panorama(float3 d) { return float2(frac(atan2(d.x, -d.z) * 0.15915494 + 0.5), sqrt(saturate(atan2(d.y, length(d.xz)) / SHORE_RISES))); }
public float3 far_light(float2 from, float3 on, EnvironmentRef sky, float strength)
{
    float3 light = environment_light(sky, on) * strength;
    if (the_lake.shore.z == 0 || on.y > 0.5) return light;
    const float2 off = from - the_lake.shore.xy;
    const float flat = max(length(on.xz), 1e-4), ahead = dot(off, on.xz) / flat, square = dot(off, off);
    float3 to = on;
    for (uint i = 0; i < 2; ++i) {
        const float2 place = on_panorama(to);
        const float away = place.y < 1 ? far_away.Load(int3(int2(place * float2(SHORE_SIZE)), 0)) : 0;       // of one texel: between land and sky there is no distance
        if (!(away > 0)) break;
        const float way = sqrt(max(ahead * ahead - square + away * away, 0)) - ahead;
        to = float3(off.x + on.x / flat * way, on.y / flat * way, off.y + on.z / flat * way);
    }
    const float2 at = on_panorama(to);
    const float4 land = at.y < 1 ? far_shore.SampleLevel(between_texels, at, 0) : float4(0);
    return light * (1 - land.a) + land.rgb;
}
// book-end: far-shore

// Of slopes that vary like this only what leans towards the viewer is seen, and the more the steeper. `a`: how much the whole is turned to the viewer; each facet by a + u.
struct Leaning {
    float seen;                             // the mean of max(0, a + u)
    float shift, variance;                  // of u, for what is seen: its mean, and how much it varies around that
};
Leaning leaning(float a, float variance)
{
    const float sigma = sqrt(max(variance, 1e-10)), x = a / sigma, density = 0.3989423 * exp(-0.5 * x * x);
    const float below = 0.5 * (1 + sign(x) * sqrt(max(1 - exp(-0.6366198 * x * x), 0)));        // the normal distribution, to 0.003
    Leaning l;
    l.seen = max(a * below + sigma * density, 1e-5);
    l.shift = sigma * sigma * below / l.seen;
    l.variance = max(sigma * sigma * sigma * (x * below + 2 * density) / l.seen - l.shift * l.shift, 0);
    return l;
}

// book-begin: facets
// What the facets of a piece of water throw back together. A few of them stand for all, each as large as the viewer sees it.
public struct Mirrored {
    public float3 light;                    // of sky and far shore, already as much as is thrown back
    public float thrown;                    // share of light that is
    public float seen;                      // mean area turned to the viewer, for one square metre of level water
    public float3 through;                  // mean normal of those one looks through
    public float3 one;                      // where one of them, by chance, throws light from
};
public static const uint FACETS = 5;
public Mirrored mirrored(Water* w, WavesSeen s, float2 at, float3 v, float2 u, float pick, EnvironmentRef sky, float strength)
{
    const float2 wind = w.wind.xy, wide = sqrt(max(s.lost, 1e-10));
    const float3 back = to_wind(wind, v);
    Mirrored m = {};
    // How large all of them are together is known exactly. Taken from these few, it would be small just when few of them throw light back, and the water at the far shore 8 % too bright.
    m.seen = leaning(dot(back, float3(-s.mean.x, 1, -s.mean.y)), dot(back.xz * back.xz, s.lost)).seen;
    float3 through = 0;
    for (uint i = 0; i < FACETS; ++i) {
        const float r = sqrt(-2 * log(max((i + u.x) / FACETS, 1e-6))), turn = 6.2831853 * (u.y + i * 0.381966);
        const float2 slope = s.mean + wide * r * float2(cos(turn), sin(turn));
        const float3 up = float3(-slope.x, 1, -slope.y), n = normalize(up);
        const float turned = max(dot(back, up), 1e-5) / (FACETS * m.seen), share = face_share(saturate(dot(n, back)), 1 / w.clearness.a, 0);
        float3 on = from_wind(wind, reflect(-back, n));
        on.y = max(abs(on.y), 1e-3);                // what is thrown down meets another wave, and goes up from there
        const float3 light = far_light(at, on, sky, strength);
        through += n * (turned * (1 - share));
        m.light += light * (turned * share);
        m.thrown += turned * share;
        if (frac(pick + i * 0.618034) * m.thrown <= turned * share) m.one = on;
    }
    m.thrown = min(m.thrown, 1);
    m.through = from_wind(wind, normalize(through + float3(0, 1e-6, 0)));
    return m;
}
// book-end: facets

// book-begin: glance
// The same in one look: at the mean of the facets that one sees, into a picture of the surroundings (lake_around.slang) that is blurred by as much as they differ. At a flat angle that is mostly upwards: slopes
// along the view tilt what is mirrored by twice their angle, those across hardly do. Hence the long streaks below every light on a lake.
public static const uint2 AROUND_SIZE = uint2(512, 128);            // kAroundSize in base/lake.h. Across: all directions; up: from the horizon to the zenith, finest at the horizon
public float3 direction_around(float2 at)
{
    const float turn = 6.2831853 * (at.x - 0.5), height = 1.5707963 * at.y * at.y;
    return float3(sin(turn) * cos(height), sin(height), -cos(turn) * cos(height));
}
public struct Glance {
    public float seen, thrown;              // as in Mirrored
    public float2 at, wide;                 // where to look in `around`, and how wide
};
public Glance glance(Water* w, WavesSeen s, float3 v)
{
    Glance g;
    const float3 back = to_wind(w.wind.xy, v);
    const float2 across = float2(-back.z, back.x) / max(length(back.xz), 1e-4);
    const float a = dot(back, float3(-s.mean.x, 1, -s.mean.y)), varied = max(dot(back.xz * back.xz, s.lost), 1e-10);
    const Leaning l = leaning(a, varied);
    g.seen = l.seen;
    // What they throw back is not a straight line over their angle, so that is asked three times (Gauss and Hermite). Those at a flat angle throw back most, and that is where to look.
    const float2 leans = back.xz * s.lost / varied, middle = s.mean - leans * l.shift;
    const float cosine = 1 / sqrt(1 + dot(middle, middle)), apart = 1.7320508 * sqrt(l.variance);
    g.thrown = 0;
    float shift = 0, square = 0;
    for (int i = -1; i <= 1; ++i) {
        const float u = l.shift + i * apart, share = (i == 0 ? 2.0 / 3 : 1.0 / 6) * face_share(saturate(max(a + u, 1e-4) * cosine), 1 / w.clearness.a, 0);
        g.thrown += share;
        shift += share * u;
        square += share * u * u;
    }
    shift /= g.thrown;
    const float varies = sqrt(max(square / g.thrown - shift * shift, 0));
    const float2 slope = s.mean - leans * shift;
    const float steep = 1 / sqrt(1 + dot(slope, slope));
    float3 on = from_wind(w.wind.xy, reflect(-back, float3(-slope.x, 1, -slope.y) * steep));
    on.y = abs(on.y);
    // An even blur over some width varies as much as a bell curve that is 3.46 times narrower. A facet that leans by one degree throws light two degrees further. In quarters of a turn:
    const float height = asin(min(on.y, 1)), up = height / 1.5707963, half_way = max(3.46 * varies / 1.5707963, 1e-4);
    const float tall = sqrt(min(up + half_way, 1)) - sqrt(max(up - half_way, 0));
    // The picture is finest at the horizon, so what is even in it counts the horizon too often. Its middle lies where the mean height is right; what would be thrown down goes up.
    const float mean = half_way > up ? (up * up + half_way * half_way) / (2 * half_way) : up;
    const float aside = 6.92 * sqrt(dot(across * across, s.lost)) * back.y / max(cos(height), 0.1) / 6.2831853;
    g.at = float2(atan2(on.x, -on.z) * 0.15915494 + 0.5, max(sqrt(max(mean - tall * tall / 12, 0)), 0.5 * tall));
    g.wide = float2(aside, tall);
    return g;
}
public float3 light_at_a_glance(Glance g) { return around.SampleGrad(far_and_wide, g.at, float2(g.wide.x, 0), float2(0, g.wide.y)).rgb * g.thrown; }
// book-end: glance

// book-begin: glitter
// The sun in such a piece of water, for light of strength 1: so many of its facets lie just right for it.
public float glitter(Water* w, WavesSeen s, float seen, float3 v, float3 to_sun)
{
    const float3 h = to_wind(w.wind.xy, normalize(v + to_sun));
    if (h.y < 0.05) return 0;
    const float2 off = -float2(h.x, h.z) / h.y - s.mean, vary = s.lost + w.body.w;
    const float apart = dot(off * off, 1 / vary);
    if (apart > 40) return 0;
    return face_share(saturate(dot(normalize(v + to_sun), v)), 1 / w.clearness.a, 0) * exp(-0.5 * apart) / (6.2831853 * sqrt(vary.x * vary.y)) / (4 * h.y * h.y * h.y * h.y * max(seen, 1e-4));
}
// book-end: glitter

public float depth_at(float2 at)
{
    if (!any(the_lake.depths.zw > 0)) return DEEPEST;
    return DEEPEST * depth_map.SampleLevel(between_texels, (at - the_lake.depths.xy) * the_lake.depths.zw, 0).r;
}
