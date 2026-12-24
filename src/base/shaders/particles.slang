// What glows in the air, drawn over the finished picture (base/particles.h).
//
//   cs_sparks            follows every spark to where it is now (sparks.slang)
//   vs_sparks fs_sparks  a line for each, as long as it flies while the picture is taken
//   vs_flames fs_flames  a rectangle for each fire, in which every pixel looks through the flames (flames.slang);
//                        fs_flames_shared: four pixels together, only in flames_shared.slang
//
// Both are drawn a second time below level water, upside down, and seen only in the water: a
// mirror shows what one would see if the world went on behind it.
import flames;
import gbuffer;
import mirrors;
import pbr;
import raytrace;
import scene_data;
import sparks;

static const uint MOST_FIRES = 4, MOST_SOURCES = 8, MOST_WATERS = 4, MOST_RECTANGLES = 20;    // as in base/particles.h

// Must match ParticlesFrame there.
struct ParticlesFrame {
    float4x4 to_screen;         // of the output, without jitter
    ViewRays view;              // the same
    ViewRays drawn;             // the view of the G-buffer
    float4 clock;               // x: seconds, y: seconds since the last step, z: strength of the fire, w: seconds that light falls on the film
    float4 film;                // x: what the picture will be multiplied by
    uint4 options;              // x: number of the last step, y: sources, z: mistake, w: sparks
    uint4 more;                 // x: 1: the mirrored distance is in x, 0: in w; y: rectangles, z: how often each spark is drawn: itself and in each water
    float4 waters;              // heights of level water
    FlameBed fires[MOST_FIRES];
    SparkSource sources[MOST_SOURCES];
    float4 rectangles[MOST_RECTANGLES];     // of fires on the screen, from 0 to 1: left, top, right, bottom
    uint4 shown[MOST_RECTANGLES];           // of each: x: the fire, y: 0: itself, n: in water n - 1
    SceneRef scene;
    Spark* sparks;
};
typealias Frame = ConstantBuffer<ParticlesFrame, ScalarDataLayout>;
[[vk::binding(8, 1)]] Frame frame;
[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;
[[vk::binding(7, 1)]] Texture2D<float4> mirrored_distance;     // how far from a mirror the thing is that one sees in it

// Deliberate mistakes (--set break=N).
static const uint kSparksThroughWalls = 425, kMirroredEverywhere = 426, kSparksAlwaysWide = 427, kCoarseEdges = 432, kSquaresShow = 550, kNobodyShares = 551;

uint source_of(uint spark)
{
    for (uint i = 0; i < min(frame.options.y, MOST_SOURCES); ++i) {
        if (spark - frame.sources[i].slots.x < frame.sources[i].slots.y) return i;
    }
    return 0;
}

#ifndef FOUR_TOGETHER
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_sparks(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= frame.options.w) return;
    const SparkSource source = frame.sources[source_of(id.x)];
    const SparkBirth b = spark_born(source, id.x - source.slots.x, frame.options.x);
    if (b.turn == kNobody) {
        frame.sparks[id.x].turn = kNobody;
        return;
    }
    frame.sparks[id.x] = spark_now(world, frame.scene, source, b, frame.options.x, frame.options.z, frame.sparks[id.x]);
}
#endif

// ---- What stands before it --------------------------------------------------------

// The four pixels of the G-buffer around the place where the camera looks along `way`, and
// how much each of them counts. The G-buffer is smaller than the picture and its rays are
// shifted a little in every frame, so this is asked by direction.
struct Around {
    float4 metres;              // how far one sees along `way`
    float4 shares;
    uint2 nearest;
};
Around around(float3 way)
{
    const ViewRays v = frame.drawn;
    const float ahead = dot(way, v.ahead.xyz);
    const float3 off = way / ahead - v.forward.xyz;
    const float2 at = float2(dot(off, v.right.xyz) / dot(v.right.xyz, v.right.xyz), dot(off, v.down.xyz) / dot(v.down.xyz, v.down.xyz)) * 0.5 + 0.5;
    const float2 last = float2(v.size.xy) - 1, place = clamp(at * float2(v.size.xy) - 0.5, float2(0), last);
    const uint2 low = uint2(place), high = min(low + 1, uint2(last));
    const float2 part = place - float2(low);
    Around a;
    a.metres = float4(distance_at(low, v), distance_at(uint2(high.x, low.y), v), distance_at(uint2(low.x, high.y), v), distance_at(high, v)) / ahead;
    a.metres = select(a.metres > 0, a.metres, float4(1e9));
    a.shares = float4((1 - part.x) * (1 - part.y), part.x * (1 - part.y), (1 - part.x) * part.y, part.x * part.y);
    a.nearest = uint2(place + 0.5);
    return a;
}

// book-begin: at-an-edge
// Where something solid ends, those four pixels see different things, and they are larger than a pixel of the picture: flames
// would end in steps. There four rays through the pixel itself say how much of it is open to what lies behind.
static const float SAME = 0.02;     // metres; flames fade over 3 cm
// On a slope the four differ as well, though nothing ends there. The steeper it is, the more. metres: the nearest and the farthest.
bool something_ends(Around a, float3 way, float2 metres)
{
    if (metres.y - metres.x < SAME) return false;
    const float wide = 2 * length(frame.drawn.right.xyz) / float(frame.drawn.size.x) * metres.x;     // a pixel there
    const float cosine = clamp(abs(dot(geometric_normal_at(a.nearest), way)), 0.05, 1);
    return metres.y - metres.x > SAME + 2.5 * wide * sqrt(1 - cosine * cosine) / cosine;
}
static const float2 PLACES[4] = {float2(-0.125, -0.375), float2(0.375, -0.125), float2(0.125, 0.375), float2(-0.375, 0.125)};
float4 how_far_back(float4 reached, float2 metres) { return saturate((reached - metres.x) / clamp(metres.y - metres.x, 1e-3, 1)); }     // a fire is no wider than a metre
float how_open(Around a, float2 metres, float2 at)
{
    if (frame.options.z == kCoarseEdges) return dot(a.shares, how_far_back(a.metres, metres));
    float4 reached = 1e9;
    for (uint i = 0; i < 4; ++i) {
        const float2 p = (at + PLACES[i]) / float2(frame.view.size.xy) * 2 - 1;
        const float3 way = normalize(frame.view.forward.xyz + p.x * frame.view.right.xyz + p.y * frame.view.down.xyz);
        bool gave_up;
        const Hit hit = trace_drawn(world, frame.scene, frame.view.camera.xyz, way, frame.view.camera.w, 1e4, gave_up);
        if (!gave_up && hit.found) reached[i] = hit.t;
    }
    return dot(how_far_back(reached, metres), float4(0.25));
}
// book-end: at-an-edge

// book-begin: in-water
// What the water at a pixel throws back, and between which distances one sees something in it; 0: there is no such water here.
float3 water_mirrors(uint2 pixel, float level, float3 way, out float from, out float to)
{
    from = 0;
    to = 1e9;
    if (frame.options.z == kMirroredEverywhere) return 1;
    if (!is_mirror(roughness_at(pixel))) return 0;
    const GSurface g = load_surface(pixel, frame.drawn);
    if (!g.exists || abs(g.position.y - level) > 0.06 || g.surface.n.y < 0.97) return 0;
    const float4 stored = mirrored_distance.Load(int3(int2(pixel), 0));
    const float mirrored = frame.more.x != 0 ? stored.x : stored.w;
    if (!(mirrored > 0)) return 0;
    from = length(g.position - frame.view.camera.xyz);
    to = from + mirrored;
    return f_schlick(surface_f0(g.surface), abs(dot(g.surface.n, way)));
}
// book-end: in-water

float3 upside_down(float3 p, uint water) { return water == 0 ? p : float3(p.x, 2 * frame.waters[water - 1] - p.y, p.z); }

// ---- Sparks ------------------------------------------------------------------------

struct SparkLine {
    float4 position : SV_Position;
    nointerpolation float4 ends : ENDS;         // on the screen, in pixels
    nointerpolation float4 light : LIGHT;       // w: half as wide as it is drawn, in pixels; 0: nothing to be seen
    nointerpolation float2 where : WHERE;       // x: metres from the eye, y: 0: itself, n: in water n - 1
};
float margin_of(SparkLine l) { return 1.5 * l.light.w + 0.5; }      // pixels around the line that are drawn

float2 on_screen(float3 p, out float ahead)
{
    const float4 clip = mul(frame.to_screen, float4(p, 1));
    ahead = clip.w;
    return (clip.xy / max(clip.w, 1e-3) * 0.5 + 0.5) * float2(frame.view.size.xy);
}

// book-begin: spark-line
// While the picture is taken a spark flies on: one sees a line. The light of a spark that is thinner than a pixel
// is spread over the pixel, and what it sends out in that time is spread over the line.
SparkLine spark_line(uint number)
{
    const uint each = frame.options.w, id = number % each, water = number / each;
    SparkLine o;
    o.position = float4(2, 2, 2, 1);
    o.ends = 0;
    o.light = 0;
    o.where = 0;
    const Spark s = frame.sparks[id];
    if (s.turn == kNobody) return o;
    const SparkSource source = frame.sources[source_of(id)];
    const SparkBirth b = spark_born(source, id - source.slots.x, frame.options.x);
    const float3 now = s.place + s.speed * frame.clock.y, half_way = s.speed * (0.5 * frame.clock.w);
    float ahead_a, ahead_b;
    const float2 p = on_screen(upside_down(now - half_way, water), ahead_a), q = on_screen(upside_down(now + half_way, water), ahead_b);
    if (!(min(ahead_a, ahead_b) > 0.15)) return o;

    const float pixel = 2 * length(frame.view.down.xyz) / float(frame.view.size.y) * ahead_a;      // metres
    const float size = b.size * 1.6 / pixel, drawn = max(size, 1), long = length(q - p);
    const float share = frame.options.z == kSparksAlwaysWide ? 1 : min(size, 1);
    o.light = float4(spark_light(source, b, frame.clock.x) * (share * min(size / max(long, size), 1)), drawn);
    o.ends = float4(p, q);
    o.where = float2(length(upside_down(now, water) - frame.view.camera.xyz), float(water));
    return o;
}

// What it adds to the picture at a place on the screen.
float3 spark_at(SparkLine l, float2 at)
{
    const float2 line = l.ends.zw - l.ends.xy;
    const float along = saturate(dot(at - l.ends.xy, line) / max(dot(line, line), 1e-6));
    const float off = length(at - l.ends.xy - along * line) / l.light.w;
    const float3 light = l.light.rgb * (0.89 * exp(-2.47 * off * off));

    const float3 way = normalize(view_ray(uint2(at), frame.view));
    const Around a = around(way);
    const uint water = uint(l.where.y);
    if (water > 0) {
        float from, to;
        const float3 share = water_mirrors(a.nearest, frame.waters[water - 1], way, from, to);
        return l.where.x > from && l.where.x < to + 0.05 ? light * share : float3(0);
    }
    if (frame.options.z == kSparksThroughWalls) return light;
    return light * dot(a.shares, select(a.metres > l.where.x - 0.02, float4(1), float4(0)));
}
// book-end: spark-line

#ifndef FOUR_TOGETHER
[shader("vertex")]
SparkLine vs_sparks(uint corner : SV_VertexID, uint number : SV_InstanceID)
{
    SparkLine o = spark_line(number);
    if (!(o.light.w > 0)) return o;
    const float2 line = o.ends.zw - o.ends.xy, along = length(line) > 0.01 ? normalize(line) : float2(1, 0), side = float2(-along.y, along.x);
    const float2 at = float2(corner == 0 || corner == 2 || corner == 3 ? -1 : 1, corner == 0 || corner == 1 || corner == 4 ? -1 : 1);
    const float2 place = (at.x < 0 ? o.ends.xy : o.ends.zw) + (along * at.x + side * at.y) * margin_of(o);
    o.position = float4(place / float2(frame.view.size.xy) * 2 - 1, 0.5, 1);
    return o;
}

[shader("fragment")]
float4 fs_sparks(SparkLine l) : SV_Target { return float4(spark_at(l, l.position.xy), 0); }
#endif

// ---- Flames ------------------------------------------------------------------------

struct FirePlace {
    float4 position : SV_Position;
    nointerpolation uint2 shown : SHOWN;
};

#ifndef FOUR_TOGETHER
[shader("vertex")]
FirePlace vs_flames(uint corner : SV_VertexID, uint number : SV_InstanceID)
{
    const float4 r = frame.rectangles[number];
    FirePlace o;
    const float2 at = float2(corner == 0 || corner == 2 || corner == 3 ? r.x : r.z, corner == 0 || corner == 1 || corner == 4 ? r.y : r.w);
    o.position = float4(at * 2 - 1, 0.5, 1);
    o.shown = frame.shown[number].xy;
    return o;
}
#endif

// book-begin: flames-at
// Where the eye looks through a pixel, and between which distances its sight ends.
struct Sight {
    float3 way;
    Around around;
    float2 metres;              // of the nearest and the farthest of those four
    bool edge;                  // something ends between them. If not, all four are parts of one surface
};
Sight sight_of(float2 at)
{
    Sight s;
    s.way = normalize(view_ray(uint2(at), frame.view));
    s.around = around(s.way);
    const float4 m = s.around.metres;
    s.metres = float2(min(min(m.x, m.y), min(m.z, m.w)), max(max(m.x, m.y), max(m.z, m.w)));
    s.edge = something_ends(s.around, s.way, s.metres);
    return s;
}

// The light of a fire along it: up to the nearer end, and behind that up to the farther one. share: of it that comes to the eye.
float3 flames_in(uint2 shown, Sight s, out float3 behind, out float3 share, uint pixels = 1, uint mine = 0)
{
    const FlameBed bed = frame.fires[shown.x];
    float3 way = s.way, eye = frame.view.camera.xyz;
    share = 1;
    behind = 0;
    if (shown.y == 0) return flames_along(bed, eye, way, 0, s.edge ? s.metres : float2(dot(s.around.metres, s.around.shares)), frame.clock.x, frame.clock.z, frame.options.z, behind, pixels, mine);
    // In water: the same fire, seen by an eye as far below the water as ours is above it.
    float from, to;
    const float level = frame.waters[shown.y - 1];
    share = water_mirrors(s.around.nearest, level, way, from, to);
    if (!any(share > 0)) return 0;
    eye.y = 2 * level - eye.y;
    way.y = -way.y;
    return flames_along(bed, eye, way, from, float2(to), frame.clock.x, frame.clock.z, frame.options.z, behind, pixels, mine);
}

float4 flames_shown(Sight s, float2 at, float3 light, float3 behind, float3 share)
{
    if (any(behind * frame.film.x > 0.01)) light += behind * how_open(s.around, s.metres, at);
    const float4 shown = flame_shown(light, frame.film.x, frame.options.z);
    return float4(share * shown.rgb, dot(share, float3(1.0 / 3)) * shown.a);
}
float4 flames_at(uint2 shown, float2 at)
{
    float3 behind, share;
    const Sight s = sight_of(at);
    const float3 light = flames_in(shown, s, behind, share);
    return flames_shown(s, at, light, behind, share);
}
// book-end: flames-at

#ifndef FOUR_TOGETHER
[shader("fragment")]
float4 fs_flames(FirePlace i) : SV_Target { return flames_at(i.shown, i.position.xy); }
#else
// book-begin: flames-shared
// A GPU draws pixels in squares of 2 x 2, and the four may look at each other's results. From close by a flame looks alike in all
// of them. So each asks at only a quarter of the places, no two at the same ones, and all four take the mean. For that, at an edge,
// all must look equally far. How much of what is behind an edge a pixel shows is its own affair.
float3 of_all_four(float3 own) { return 0.25 * (own + QuadReadAcrossX(own) + QuadReadAcrossY(own) + QuadReadAcrossDiagonal(own)); }
// From afar a tongue of flame is only a few pixels wide, and one would see the squares. But then there are few pixels as well.
static const float NOBODY_SEES = 0.0032;     // metres: how wide a pixel may be at the fire
bool squares_show(FlameBed bed)
{
    if (frame.options.z == kSquaresShow || frame.options.z == kNobodyShares) return frame.options.z == kNobodyShares;
    return 2 * length(frame.view.down.xyz) / float(frame.view.size.y) * distance(frame.view.camera.xyz, bed.middle.xyz) > NOBODY_SEES;
}
[shader("fragment")]
float4 fs_flames_shared(FirePlace i) : SV_Target
{
    if (squares_show(frame.fires[i.shown.x])) return flames_at(i.shown, i.position.xy);
    Sight s = sight_of(i.position.xy);
    const float2 m = s.metres, x = QuadReadAcrossX(m), y = QuadReadAcrossY(m), d = QuadReadAcrossDiagonal(m);
    s.metres = float2(min(min(m.x, x.x), min(y.x, d.x)), max(max(m.y, x.y), max(y.y, d.y)));
    const float edge = s.edge ? 1 : 0;
    s.edge = edge + QuadReadAcrossX(edge) + QuadReadAcrossY(edge) + QuadReadAcrossDiagonal(edge) > 0;
    const uint2 place = uint2(i.position.xy) & 1;
    float3 behind, share;
    const float3 light = flames_in(i.shown, s, behind, share, 4, place.x * 2 + (place.x ^ place.y));
    return flames_shown(s, i.position.xy, of_all_four(light), of_all_four(behind), share);
}
// book-end: flames-shared
#endif

#ifndef FOUR_TOGETHER
// The same picture without a rasterizer, for tests on the processor: every pixel asks every fire and every spark.
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> picture;
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_particles(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= frame.view.size.xy)) return;
    const float2 at = float2(id.xy) + 0.5, share = at / float2(frame.view.size.xy);
    float3 light = 0, behind = picture[id.xy].rgb;
    for (uint n = 0; n < min(frame.more.y, MOST_RECTANGLES); ++n) {
        const float4 r = frame.rectangles[n];
        if (all(share > r.xy) && all(share < r.zw)) {
            const float4 flames = flames_at(frame.shown[n].xy, at);
            behind = behind * (1 - flames.a) + flames.rgb;
        }
    }
    for (uint n = 0; n < frame.options.w * frame.more.z; ++n) {
        const SparkLine l = spark_line(n);
        if (!(l.light.w > 0)) continue;
        const float2 line = l.ends.zw - l.ends.xy, along = length(line) > 0.01 ? normalize(line) : float2(1, 0), off = at - l.ends.xy;
        const float far = dot(off, along), beside = abs(dot(off, float2(-along.y, along.x)));
        if (beside < margin_of(l) && far > -margin_of(l) && far < length(line) + margin_of(l)) light += spark_at(l, at);
    }
    picture[id.xy] = float4(behind + light, picture[id.xy].a);
}
#endif
