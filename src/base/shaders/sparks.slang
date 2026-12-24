// Sparks: where each of them is, and how bright (base/particles.h). Nothing here
// draws or knows a picture; particles.slang does.
//
// A spark is a number. Which spark it is just now, when it was born and how it
// flew off follows from that number and from the clock. Only its way since then has to be
// followed in small steps of time, always the same ones, however many pictures are made in a second.
// Where the last picture left off is kept, but that merely saves work: whoever does
// not find it there begins at the birth and arrives at the same place.
module sparks;

import raytrace;
import scene_data;

public static const uint kNobody = 0xffffffff;      // no such spark in this moment
public static const uint STEPS_PER_SECOND = 120;    // kStepsPerSecond in base/particles.h
static const float STEP = 1.0 / STEPS_PER_SECOND;
static const uint LONGEST = 264;                    // steps that a spark lives at most, kLongestSpark
static const float GRAVITY = 9.81;

public static const uint kThrownByFire = 0, kLooseContact = 1;      // SparkKind

// Must match SparkSource in base/particles.h.
public struct SparkSource {
    public float4 from;         // the middle of the place they come from, w: its radius
    public float4 towards;      // metres per second. From a fire: upwards in y, the speed of the hot air
    public uint4 slots;         // x: its first spark, y: how many, z: steps after which each is born again, w: SparkKind
    public uint2 turn;          // of a loose contact: x: the step of its turn in which it fails,
                                // y: that in which it does so once more
    public float2 wind;         // metres per second along x and z in the hardest gust
};
// Must match SparkState. What is kept of each.
public struct Spark {
    public float3 place;
    public uint turn;           // which life of this number it is
    public float3 speed;
    public uint age;            // steps for which place and speed hold
};
// How a life begins.
public struct SparkBirth {
    public uint turn;           // kNobody: there is none now
    public uint age;            // steps since then
    public float life;          // steps
    public float size;          // its diameter in metres
    public float3 place, speed;
};

// Deliberate mistakes (--set break=N).
static const uint kNoBounce = 420, kNoAir = 421, kKeepsOldPlace = 422;

// Three numbers from 0 to 1 for a spark's life.
public float3 spark_random(uint spark, uint turn, uint number)
{
    uint h = spark * 0x8da6b343u ^ turn * 0xd8163841u ^ number * 0xcb1ab31fu;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    h ^= h >> 15;
    return float3(float(h & 2047) / 2048, float(h >> 11 & 2047) / 2048, float(h >> 22) / 1024);
}
float3 any_direction(float2 u)
{
    const float up = 2 * u.x - 1, side = sqrt(max(1 - up * up, 0)), turn = 6.2831853 * u.y;
    return float3(side * cos(turn), up, side * sin(turn));
}

// book-begin: spark-birth
// The life that number `slot` of a source leads at a step of the clock. Lives follow each
// other: every slots.z steps a new one. In a fire the numbers take turns, so that
// sparks come all the time, but wood crackles: in some tenths of a second three times as
// many come as in others. A loose contact fails for all of them at once.
public SparkBirth spark_born(SparkSource source, uint slot, uint step)
{
    SparkBirth b;
    b.turn = kNobody;
    b.age = 0;
    b.life = 0;
    b.size = 0;
    b.place = 0;
    b.speed = 0;
    const bool fire = source.slots.w == kThrownByFire;
    const uint period = source.slots.z, spark = source.slots.x + slot;
    const uint shifted = step + (fire ? slot * period / source.slots.y : 0), turn = shifted / period;
    const float3 r = spark_random(spark, turn, 0), q = spark_random(spark, turn, 1), s = spark_random(spark, turn, 2);
    uint begins = uint(r.x * float(period) / float(source.slots.y));
    if (!fire) begins = r.x < 0.65 ? source.turn.x + uint(r.y * 5) : source.turn.y + uint(r.y * 14);
    const uint since = shifted % period;
    if (since < begins) return b;
    b.age = since - begins;
    if (fire) {
        const uint born = step - min(b.age, step);
        const float lively = spark_random(source.slots.x, born / 22, 3).x;
        if (r.y > (lively > 0.72 ? 1.0 : 0.3)) return b;
        b.life = lerp(40, 250, r.z * sqrt(r.z));
        b.size = 0.0011 + 0.0016 * q.x * q.x * q.x;
        const float turned = 6.2831853 * q.y;
        const float2 out = float2(cos(turned), sin(turned)) * sqrt(q.z);
        b.place = source.from.xyz + source.from.w * float3(out.x, 0, out.y);
        b.speed = float3(out.x * 0.9, lerp(0.3, 1.6, s.x), out.y * 0.9) + 0.5 * (s - 0.5);
    } else {
        b.life = lerp(40, 215, r.z);
        b.size = lerp(0.0007, 0.0019, q.x);
        b.place = source.from.xyz + source.from.w * (s - 0.5);
        b.speed = source.towards.xyz + any_direction(q.yz) * lerp(0.2, 2.5, s.y);
    }
    if (float(b.age) < b.life) b.turn = turn;
    return b;
}
// book-end: spark-birth

// book-begin: swirl
// Air that turns: eight waves of 1.1 metres down to 11 centimetres, each with a speed that stands
// at a right angle to the way it runs. So no air is made or lost anywhere. The larger ones
// are the faster ones, as in real turbulence. In metres per second, about 1 in the mean.
public float3 swirl(float3 p, float seconds)
{
    float3 sum = 0;
    float wave = 1.1;
    for (uint i = 0; i < 8; ++i) {
        const float up = 0.875 - 0.25 * float(i), side = sqrt(1 - up * up), turn = 2.3999632 * float(i);
        const float3 along = float3(side * cos(turn), up, side * sin(turn));
        const float3 across = normalize(cross(along, float3(0.3, 0.5, -0.8))), other = cross(along, across);
        const float fast = pow(wave, 1.0 / 3), angle = 6.2831853 * (dot(along, p) / wave + 0.35 * fast / wave * seconds) + 2.1 * float(i);
        sum += fast * (cos(angle) * across + sin(angle) * other);
        wave *= 0.72;
    }
    return 0.6 * sum;
}
// book-end: swirl

// The gusts of base/wind.h.
float2 wind_at(float2 strongest, float seconds, float z)
{
    const float t = 2 * 3.14159265 / 24 * (seconds + z / 1.5);
    return strongest * smoothstep(0.1, 0.7, -(0.5 * sin(t) + 0.3 * sin(2 * t + 1.9) + 0.2 * sin(3 * t + 4.1)));
}

// What the air does at a place.
public float3 air_at(SparkSource source, float3 p, float seconds)
{
    const float2 gust = wind_at(source.wind, seconds, p.z);
    const float3 wind = float3(gust.x, 0, gust.y);
    if (source.slots.w != kThrownByFire) return wind + 0.35 * swirl(p, seconds);
    // Hot air rises over a fire in a column that gets wider and slower.
    const float3 d = p - source.from.xyz;
    const float high = max(d.y, 0), wide = source.from.w + 0.08 + 0.2 * high;
    const float inside = exp(-dot(d.xz, d.xz) / (wide * wide));
    return wind + float3(0, source.towards.y * inside * exp(-high / 3.5), 0) + 0.45 * swirl(p, seconds);
}

// book-begin: spark-step
// One step of time. Air drags a spark along, a small one at once and a heavy one slowly:
// after `lag` seconds two thirds of the difference are gone. How fast it would fall in still air
// says the same thing in another way, and is what one knows of sparks.
void spark_step(RaytracingAccelerationStructure world, SceneRef scene, SparkSource source, SparkBirth b, float seconds, uint mistake, inout Spark s)
{
    const float falls = source.slots.w == kThrownByFire ? 0.9 * b.size / 0.0015 : 7.0;
    const float lag = falls / GRAVITY;
    const float3 air = mistake == kNoAir ? float3(0) : air_at(source, s.place, seconds);
    const float3 before = s.speed;
    const float3 at_last = air - float3(0, falls, 0);
    s.speed = at_last + (s.speed - at_last) * exp(-STEP / lag);
    const float3 way = 0.5 * (before + s.speed) * STEP;
    const float metres = length(way);
    if (metres > 1e-6 && mistake != kNoBounce) {
        // Something there? Then it jumps off, with a third of its speed.
        bool gave_up;
        const Hit hit = trace_closest_checked(world, scene, s.place, way / metres, 0, metres + 0.002, gave_up);
        if (hit.found) {
            const float3 n = hit_normal(scene, hit, way);
            s.place += way / metres * max(hit.t - 0.002, 0) + 0.001 * n;
            const float into = min(dot(s.speed, n), 0);
            s.speed = 0.6 * (s.speed - into * n) - 0.33 * into * n;
            return;
        }
    }
    s.place += way;
}

// Where it is at a step of the clock, from where it was when somebody last asked.
public Spark spark_now(RaytracingAccelerationStructure world, SceneRef scene, SparkSource source, SparkBirth b, uint step, uint mistake, Spark s)
{
    if (mistake == kKeepsOldPlace ? s.age == kNobody : s.turn != b.turn || s.age > b.age) {
        s.place = b.place;
        s.speed = b.speed;
        s.age = 0;
    }
    s.turn = b.turn;
    // The time of each step comes from its number, not from the clock now: else its last digits would
    // depend on when somebody asks. It starts again after an hour.
    const uint born = step - b.age, most = min(b.age, LONGEST);
    while (s.age < most) {
        spark_step(world, scene, source, b, float((born + s.age) & 0x7ffff) * STEP, mistake, s);
        ++s.age;
    }
    return s;
}
// book-end: spark-step

// The normal of the triangle that was hit, on the side from which one came.
float3 hit_normal(SceneRef scene, Hit hit, float3 way)
{
    StoredInstance* i = scene.instances + hit.instance;
    float3 corners[3];
    for (uint k = 0; k < 3; ++k) corners[k] = to_world(i, load_position(scene.vertices, i->first_vertex + scene.indices[i->first_index + 3 * hit.triangle + k]));
    const float3 n = cross(corners[1] - corners[0], corners[2] - corners[0]);
    const float length2 = dot(n, n);
    if (!(length2 > 0)) return float3(0, 1, 0);
    return n * ((dot(n, way) > 0 ? -1 : 1) / sqrt(length2));
}

// book-begin: glow
// The colour of something that glows, by its temperature in Kelvin: Planck's law at one wavelength for each
// colour. 1 is the red light at 1500 K. A little hotter means much brighter: at 1900 K it is 27 times as much.
public float3 glow_of(float kelvin)
{
    const float3 waves = float3(610e-9, 550e-9, 465e-9);
    const float3 share = 0.014388 / waves;
    const float3 fifth = pow(waves / 610e-9, float3(-5));
    return fifth * (exp(share.x / 1500) - 1) / (exp(share / kelvin) - 1);
}
// book-end: glow

// What a spark sends out. It cools down while it flies, and flickers.
public float3 spark_light(SparkSource source, SparkBirth b, float seconds)
{
    const float x = saturate(float(b.age) / b.life);
    if (source.slots.w == kThrownByFire) return 20 * glow_of(1750 - 620 * pow(x, 1.4)) * (1 + 0.35 * sin(50 * seconds + 20 * b.life));
    return 1.6 * glow_of(2150 - 950 * pow(x, 1.3)) * saturate(4 * (1 - x));
}
