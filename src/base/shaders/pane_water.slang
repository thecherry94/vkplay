// Where drops of rain are on a window pane, and how their surface leans. For
// pane_drops.slang, which knows what one sees in them.
//
// Nothing is remembered from frame to frame. Where a drop is follows from its
// place on the pane and from the clock, so the same moment always has the same
// drops. The pane is divided into lanes from top to bottom. In each a large drop
// runs down now and then, and takes along what sits on its way. So whether a
// small drop is there depends on how long ago the last large one has come by.
module pane_water;

import rain_data;

// Must match WetPane in base/pane_drops.h.
public struct WetPane {
    public float4 corner, edge1, edge2;    // in the world; w of corner: 1 if it is only the triangle between the two edges
    public float4 right, down, out;        // unit vectors: along the pane, and towards the rain
    public float4 to_edges;                // turns metres along right and down into shares of the two edges
    public float4 reach;                   // from where to where the pane goes: along right in xy, along down in zw
    public uint4 numbers;                  // x: its first number in the table of what rain reaches, y: its own number
};
public float2 in_edges(WetPane p, float2 at) { return at.x * p.to_edges.xy + at.y * p.to_edges.zw; }
// Must match PaneRain there.
public struct PaneRain {
    public float amount, clock;            // as in Rain
    public uint mistake, unused;
    public float* reached;                 // how much of the rain gets where, from 0 to 1: PARTS x PARTS for each pane
    public Lane* lanes;                    // LANES for each pane of this frame
    public Track* tracks;                  // LANES x ROWS for each of them
    public uint2 also_unused;
};
static const uint PARTS = 32;               // kPaneParts
public static const uint LANES = 128, ROWS = 256;       // kPaneLanes, kPaneRows

// In metres and seconds. The clock starts again after 256 seconds: 40 turns.
static const float LANE = 0.04;             // kPaneLane; one running drop at most in each, at any time
static const uint TURNS = 40;
static const float TURN = 256.0 / TURNS;    // from one drop to the next
static const float HANGS = 1.5;             // so long a drop grows before it is heavy enough
static const float STEP = 0.07, STEP_TAKES = 0.42;      // then it goes on in jerks: so far, in so much time,
static const float SLIDES = 0.45;           //   of which it moves for this share and sticks for the rest
static const float SMALLEST = 0.0034, LARGEST = 0.0054; // radius of a drop that runs
static const float ROUND = 0.92;            // sine of the slope at the rim of a drop: 67 degrees
static const float BEAD = 0.009;            // what stays behind breaks into beads, one for each such stretch

// Deliberate mistakes (--set break=N): running drops leave no track; they run
// upwards; small drops are not washed away. More are in pane_drops.slang and .h.
static const uint kNoTrack = 301, kRunsUp = 302, kNothingWashedAway = 303;

// What a line of sight meets on the pane.
public struct Water {
    public bool there;
    public float2 lean;         // how its surface leans, along right and down: the sine of the slope, away from its middle
};
Water no_water()
{
    Water w;
    w.there = false;
    w.lean = 0;
    return w;
}
// From 0 to 1, smooth along x, with a new number at every whole x.
float wander(float x, int lane, uint number)
{
    const float low = floor(x), part = x - low;
    return lerp(rain_random(int2(lane, int(low)), number).x, rain_random(int2(lane, int(low) + 1), number).x, part * part * (3 - 2 * part));
}
float reached(PaneRain rain, WetPane p, float2 at)
{
    const uint2 part = min(uint2(saturate(in_edges(p, at)) * PARTS), PARTS - 1);
    return rain.reached[p.numbers.x + part.y * PARTS + part.x];
}

// book-begin: runner
// The drop that runs down a lane in one turn of the clock.
struct Runner {
    bool exists;
    float from, radius;         // where it starts, along down; how large it gets
    float seconds;              // since its turn began
    int lane;
    uint number;                // of the turn: the same drop always has the same one
};
// before: 0 for the turn that is on, 1 for the last one.
Runner runner(PaneRain rain, WetPane p, int lane, uint before)
{
    const uint own = 30000 + 64 * p.numbers.y;
    const float turn = rain.clock / TURN + rain_random(int2(lane, 0), own).x;
    Runner r;
    r.number = own + 1 + (uint(turn) + TURNS - before) % TURNS;
    const float3 random = rain_random(int2(lane, 1), r.number);
    r.seconds = (frac(turn) + float(before)) * TURN;
    r.from = lerp(p.reach.z, p.reach.w, random.x);
    r.radius = lerp(SMALLEST, LARGEST, random.y);
    r.lane = lane;
    r.exists = random.z < 0.9 * rain.amount * reached(rain, p, float2((float(lane) + 0.5) * LANE, r.from));
    return r;
}
uint turn_before(WetPane p, uint number)
{
    const uint own = 30000 + 64 * p.numbers.y + 1;
    return own + (number - own + TURNS - 1) % TURNS;
}
// Its way is crooked, up to 1.4 cm beside the middle of the lane. Most of that is
// the same for all drops of a lane, since water likes to go where it is wet.
float way_of(Runner r, float down)
{
    return 0.016 * (wander(down / 0.09, r.lane, 29000) - 0.5) + 0.011 * (wander(down / 0.034, r.lane, r.number) - 0.5);
}
// How long it needs for a way, and how far it gets in a time. Each step has a
// place where the drop sticks until it has gathered enough water to go on. The one
// question is the other turned round, and neither needs a loop.
float sticks_at(Runner r, float step) { return 0.1 + 0.8 * rain_random(int2(r.lane, int(step) + 100), r.number).y; }
float takes(Runner r, float way)
{
    const float steps = way / STEP, step = floor(steps), part = steps - step;
    return STEP_TAKES * (step + SLIDES * part + (part > sticks_at(r, step) ? 1 - SLIDES : 0));
}
float gets(Runner r, float seconds)
{
    const float steps = max(seconds, 0) / STEP_TAKES, step = floor(steps), part = steps - step;
    return STEP * (step + max(min(part / SLIDES, sticks_at(r, step)), (part - (1 - SLIDES)) / SLIDES));
}
// It gathers water while it hangs, and what it leaves behind uses it up: when
// its turn is over, it is gone.
static const float FARTHEST = STEP * (TURN - HANGS) / STEP_TAKES;
// How many seconds ago it has passed a height. Below 0: it does not, or not yet.
float passed(PaneRain rain, Runner r, float down)
{
    const float way = rain.mistake == kRunsUp ? r.from - down : down - r.from;
    return r.exists && way >= 0 && way < FARTHEST ? max(r.seconds - HANGS - takes(r, way), -1) : -1;
}
// book-end: runner

// book-begin: tracks
// What a pixel wants to know of the drops that run is the same for all pixels
// around it. So it is worked out once for each frame: for each lane, and at 256
// heights in it. Of the last two drops of a lane only the later one still runs.
public struct Lane {
    float down, radius;         // where the middle of the running drop is, and how large it is; 0: there is none
    float tail;                 // how far it is drawn out above
    uint turn;                  // the number of the last drop
    float2 largest;             // how large the last two get
    float2 unused;
};
public struct Track {
    float2 way;                 // of the last two drops: how far beside the middle of the lane they pass here,
    float2 ago;                 //   and how many seconds ago; below 0: they do not, or not yet
};
int first_lane(WetPane p) { return int(floor(p.reach.x / LANE)); }
float row_at(WetPane p, float down) { return (down - p.reach.z) * (float(ROWS - 1) / (p.reach.w - p.reach.z)); }

public void find_tracks(PaneRain rain, WetPane p, uint lane, uint row)
{
    const int own = first_lane(p) + int(lane);
    const float down = lerp(p.reach.z, p.reach.w, float(row) / float(ROWS - 1));
    const Runner last = runner(rain, p, own, 0), before = runner(rain, p, own, 1);
    Track track;
    track.way = float2(way_of(last, down), way_of(before, down));
    track.ago = float2(passed(rain, last, down), passed(rain, before, down));
    rain.tracks[(p.numbers.z * LANES + lane) * ROWS + row] = track;
    if (row != 0) return;
    Lane l;
    const float ran = gets(last, last.seconds - HANGS);
    l.down = rain.mistake == kRunsUp ? last.from - ran : last.from + ran;
    l.radius = last.exists ? last.radius * sqrt(saturate(last.seconds / HANGS) * saturate(1 - ran / FARTHEST)) : 0;
    l.tail = ran > 0 ? 2.1 : 1.15;          // round below, drawn out above as soon as it runs
    l.turn = last.number;
    l.largest = float2(last.radius, before.radius);
    l.unused = 0;
    rain.lanes[p.numbers.z * LANES + lane] = l;
}
// book-end: tracks

// book-begin: around
// All water at a place and up to `reach` metres around it, in a form that is
// quickly asked: a pixel looks for it once and then asks at four points. The
// middles are counted from the place. Most places have nothing.
public struct Around {
    public bool any;
    float3 running;             // the middle of a running drop, and one over its radius; 0: there is none
    float tail;                 // how far it is drawn out above
    float4 rib;                 // of what it leaves behind: its middle, across; half its width; one over its radius there; how it leans along down
    float2 small, x, y;         // the middle of a small drop; its axes, divided by its radius along them
};

// Not `Around a = {}`: for a struct with members that are not public, slangc
// fills in only the others and leaves these as they are.
public Around nothing_around()
{
    Around a;
    a.any = false;
    a.running = 0;
    a.tail = 1;
    a.rib = 0;
    a.small = 0;
    a.x = 0;
    a.y = 0;
    return a;
}

// What a running drop leaves behind: first a thin rib of water, which soon breaks into beads.
float4 left_behind(float down, float ago, float largest, int lane, uint number)
{
    const float bead = floor(down / BEAD);
    const float3 random = rain_random(int2(lane, int(bead) + 5000), number);
    const float from_middle = down - (bead + 0.35 + 0.3 * random.x) * BEAD;
    // Beads dry up before the lane has its turn again.
    const float size = random.z < 0.2 ? 0 : largest * lerp(0.18, 0.5, random.y * random.y) * (1 - smoothstep(0.6 * TURN, TURN, ago));
    const float pinched = saturate((ago - 0.25 - 1.1 * wander(down / 0.021, lane, number + 64000)) / 0.3);
    const float wide = lerp(0.5 * largest, sqrt(max(size * size - from_middle * from_middle, 0)), pinched);
    return float4(0, wide, 1 / max(lerp(wide, size, pinched), 1e-5), pinched * clamp(from_middle / max(size, 1e-5), -1, 1));
}

uint lane_at(WetPane p, float across) { return p.numbers.z * LANES + uint(int(floor(across / LANE)) - first_lane(p)) % LANES; }
float from_lane(float across) { return across - (floor(across / LANE) + 0.5) * LANE; }

static const float LONG_AGO = 1000;
// Drops that sit where they have landed: squares of three sizes, with one drop at
// most in each and all of it inside; many small ones and few large ones. Each
// size has its squares askew in another way, so that no rows are seen.
static const float3 SQUARES = float3(0.023, 0.0095, 0.0039), CHANCE = float3(0.32, 0.58, 0.85);
static const float3 FINEST = float3(0.10, 0.12, 0.16), COARSEST = float3(0.20, 0.27, 0.32);     // radius, in squares
static const float2 ASKEW[3] = { float2(0.921, 0.390), float2(0.788, -0.616), float2(0.545, 0.839) };   // cosine and sine
struct Small {
    float2 from;                // from its middle to the place, along its axes
    float radius, chance, late; // up to 1.2 times that far it can reach, being an ellipse
    float longer;
};
// One random number has to do for all: whether it is there, its place, how large and when.
Small small_in_square(uint k, uint own, float2 at)
{
    const float2 x = ASKEW[k], y = float2(-x.y, x.x);
    const float2 turned = float2(dot(at, x), dot(at, y)) / SQUARES[k], square = floor(turned);
    const uint bits = rain_bits(int2(square), own + k);
    const float size = float(bits >> 24 & 15) / 15, edge = 1.2 * COARSEST[k];
    const float2 place = float2(bits >> 10 & 127, bits >> 17 & 127) / 127;
    Small s;
    s.from = (turned - square - edge - (1 - 2 * edge) * place) * SQUARES[k];
    s.radius = lerp(FINEST[k], COARSEST[k], size * size) * SQUARES[k];
    s.chance = float(bits & 1023) / 1024 / CHANCE[k];
    s.late = float(bits >> 28) / 16;
    s.longer = 0.36 * (place.x - 0.5);
    return s;
}
// `track`, `largest`: of the lane, at the height of the place.
void find_small_drop(PaneRain rain, WetPane p, float2 at, float reach, Track track, float2 largest, inout Around a)
{
    const float falls = rain.amount * reached(rain, p, at);
    for (uint k = 0; k < 3; ++k) {
        const Small s = small_in_square(k, 31500 + 4 * p.numbers.y, at);
        if (s.chance >= falls || length(s.from) >= 1.2 * s.radius + reach) continue;
        const float2 x = ASKEW[k], y = float2(-x.y, x.x), middle = -s.from.x * x - s.from.y * y;    // from the place
        // How long ago has a running drop washed it away? It draws in whatever it
        // touches, and a little more. (Asked is the height of the pixel, not of
        // the drop: that is a few milliseconds off, and nothing has to be read for it.)
        const bool2 wet = track.ago > 0 && abs(from_lane(at.x) + middle.x - track.way) < 1.3 * largest + 0.6 * s.radius;
        const float ago = rain.mistake == kNothingWashedAway ? LONG_AGO : wet.x ? track.ago.x : wet.y ? track.ago.y : LONG_AGO;
        // After that it takes a while until a drop lands here again, and then it grows.
        const float since = ago - 0.8 * TURN * s.late;
        if (since <= 0) continue;
        const float across = s.radius * lerp(0.55, 1, saturate(since / (0.2 * TURN)));
        const float2 axes = float2(1 + s.longer, 1 - s.longer) / across;
        if (length(s.from * axes) > 1 + 1.2 * reach / across) continue;     // a smaller one may be there
        a.any = true;
        a.small = middle;
        a.x = x * axes.x;
        a.y = y * axes.y;
        return;
    }
}

// `at`: metres along right and down, from the corner of the pane.
public Around around(PaneRain rain, WetPane p, float2 at, float reach)
{
    Around a = nothing_around();
    const uint lane = lane_at(p, at.x);
    const Lane l = rain.lanes[lane];
    const float beside = from_lane(at.x), row = clamp(row_at(p, at.y), 0, float(ROWS) - 1.001);
    const Track above = rain.tracks[lane * ROWS + uint(row)], below = rain.tracks[lane * ROWS + uint(row) + 1];
    const Track closest = frac(row) < 0.5 ? above : below;
    const float2 way = lerp(above.way, below.way, frac(row)) - beside, ago = lerp(above.ago, below.ago, frac(row));
    a.tail = l.tail;
    if (abs(way.x) < l.radius + reach && at.y - l.down < l.radius + reach && l.down - at.y < l.tail * l.radius + reach) {
        a.any = true;
        a.running = float3(way.x, l.down - at.y, 1 / l.radius);
    }
    const bool2 passed = above.ago >= 0 && below.ago >= 0 && abs(way) < 0.5 * l.largest + reach;
    if (any(passed) && rain.mistake != kNoTrack) {
        const uint i = passed.x ? 0 : 1;
        const float4 rib = left_behind(at.y, ago[i], l.largest[i], first_lane(p) + int(lane - p.numbers.z * LANES), i == 0 ? l.turn : turn_before(p, l.turn));
        if (abs(way[i]) < rib.y + reach) {
            a.any = true;
            a.rib = float4(way[i], rib.yzw);
        }
    }
    find_small_drop(rain, p, at, reach, closest, l.largest, a);
    return a;
}

// `off`: metres from the place for which `a` was made.
public Water water_at(Around a, float2 off)
{
    Water w = no_water();
    const float2 on_small = float2(dot(off - a.small, a.x), dot(off - a.small, a.y));
    if (any(a.x != 0) && dot(on_small, on_small) < 1) {
        w.there = true;
        w.lean = on_small.x * normalize(a.x) + on_small.y * normalize(a.y);
    }
    const float beside = off.x - a.rib.x;
    if (abs(beside) < a.rib.y) {
        w.there = true;
        w.lean = float2(beside * a.rib.z, a.rib.w);
        w.lean /= max(length(w.lean), 1);
    }
    float2 on_running = (off - a.running.xy) * a.running.z;
    if (on_running.y < 0) on_running.y /= a.tail;
    if (a.running.z > 0 && dot(on_running, on_running) < 1) {
        w.there = true;
        w.lean = on_running;
    }
    w.lean *= ROUND;
    return w;
}
// book-end: around
