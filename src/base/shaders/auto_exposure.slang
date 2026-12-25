// How bright a picture has to be shown (base/auto_exposure.h): a histogram of
// its brightness, the mean of the part that matters, and the slow way from
// yesterday's answer to today's. All of it stays on the GPU.

static const uint kBins = 128;          // steps of a quarter of a stop
static const float kPerStop = 4;
static const float kLowest = -16;       // the first bin: 2^-16. The last: 2^15.75
static const uint kCopies = 8;          // of the histogram; must match auto_exposure.h
static const uint kWhole = 16;          // what one pixel adds, split between two bins

// Must match ExposureMemory in base/auto_exposure.h.
struct Memory {
    uint counted[kBins * kCopies];
    uint histogram[kBins];
    float stops;                        // what the picture is multiplied by, as a power of two ...
    float factor;                       // ... and as a number
    float seen, low;                    // brightness of the scene, and of its darker part, to which the eye has got used; for local_tone.slang
};

// Must match ExposurePush in base/auto_exposure.h.
struct Push {
    Memory* memory;
    float2* report;                     // stops and the scene's brightness, for the CPU, which reads them later
    uint2 picture;                      // pixels
    float darkest, brightest;           // shares of the pixels that do not count
    float strength;                     // 1: every scene ends up equally bright; 0: nothing happens
    float least, most;                  // stops
    float to_lighter, to_darker;        // share of the way that is gone in this frame; 1: all of it
    uint mistake;
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Texture2D<float4> picture;
[[vk::binding(1, 0)]] SamplerState between;

// Deliberate mistakes (--set break=N).
static const uint kEverythingCounts = 116, kSpeedsSwapped = 117, kSeenAtOnce = 668;

void add_to(uint* counter, uint amount)
{
    __target_switch
    {
    case cpp: *counter += amount;                   // a test, with a single thread
    default: InterlockedAdd(*counter, amount);
    }
}

// book-begin: measure
// One read in the middle of every 4x4 pixels sees the four around it. A pixel
// between two bins counts in both, so that nothing jumps when a scene slowly
// gets lighter. Eight copies of the histogram: neighbours, which are often equally
// bright, would otherwise queue up to change the same number.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_measure(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= (push.picture + 3) / 4)) return;
    const float2 at = min(4 * float2(id.xy) + 2, float2(push.picture) - 0.5);
    float3 c = picture.SampleLevel(between, at / float2(push.picture), 0).rgb;
    c = select(c > 0, min(c, 65504), float3(0));    // comparisons with "not a number" are false
    const float brightness = max(dot(c, float3(0.2126, 0.7152, 0.0722)), 1e-10);
    const float place = clamp((log2(brightness) - kLowest) * kPerStop, 0, kBins - 1.001);
    const uint bin = uint(place), upper = uint((place - bin) * kWhole + 0.5);
    uint* counted = &push.memory->counted[(id.x % kCopies) * kBins + bin];
    add_to(counted, kWhole - upper);
    add_to(counted + 1, upper);
}

// One histogram from the copies, which are emptied for the next frame.
[shader("compute")]
[numthreads(kBins, 1, 1)]
void cs_gather(uint3 id : SV_DispatchThreadID)
{
    uint sum = 0;
    for (uint i = 0; i < kCopies; ++i) {
        uint* counted = &push.memory->counted[i * kBins + id.x];
        sum += *counted;
        *counted = 0;
    }
    push.memory->histogram[id.x] = sum;
}
// book-end: measure

// The mean of the logarithm for the pixels from here to there, lined up from dark to bright.
static const float kLowFrom = 0.1, kLowTo = 0.4;    // shares of the pixels: a meadow below a sky, but not its black corners
float mean_between(float from, float to)
{
    float before = 0, taken = 0, sum = 0;
    for (uint i = 0; i < kBins; ++i) {
        const float next = before + push.memory->histogram[i];
        const float part = max(min(next, to) - max(before, from), 0);
        taken += part;
        sum += part * i;
        before = next;
    }
    return kLowest + sum / max(taken, 1) / kPerStop;
}

// book-begin: adapt
[shader("compute")]
[numthreads(1, 1, 1)]
void cs_adapt()
{
    const uint2 places = (push.picture + 3) / 4;
    const float count = float(places.x * places.y * kWhole);
    // Lined up from dark to bright, only the pixels from here to there count.
    const bool all = push.mistake == kEverythingCounts;
    const float from = all ? 0 : count * push.darkest, to = all ? count : count * (1 - push.brightest);
    float before = 0, taken = 0, sum = 0;
    for (uint i = 0; i < kBins; ++i) {
        const float next = before + push.memory->histogram[i];
        const float part = max(min(next, to) - max(before, from), 0);
        taken += part;
        sum += part * i;
        before = next;
    }
    if (taken <= 0) return;                         // no picture
    const float brightness = kLowest + sum / taken / kPerStop;    // the mean of the logarithm: as eyes judge
    const float grey = -2.474;                      // log2(0.18): what a photographer calls the middle
    const float target = clamp(push.strength * (grey - brightness), push.least, push.most);

    // An eye that walks out into the sun is quick, one that walks into a
    // cellar slow.
    const float now = push.memory->stops;
    const bool scene_is_lighter = (target < now) != (push.mistake == kSpeedsSwapped);
    const float share = scene_is_lighter ? push.to_lighter : push.to_darker;
    const float stops = share >= 1 ? target : now + (target - now) * share;
    push.memory->stops = stops;
    push.memory->factor = exp2(stops);
    *push.report = float2(stops, brightness);

    // Whoever makes areas alike (local_tone.slang) goes by the same brightness, got used to in the same time. Were it always that of
    // this frame, everything would jump one way first and then follow the exposure the other way.
    const bool lighter = (brightness > push.memory->seen) != (push.mistake == kSpeedsSwapped);
    const float gone = push.mistake == kSeenAtOnce ? 1 : lighter ? push.to_lighter : push.to_darker;
    const float low = mean_between(count * kLowFrom, count * kLowTo);
    push.memory->seen = gone >= 1 ? brightness : lerp(push.memory->seen, brightness, gone);
    push.memory->low = gone >= 1 ? low : lerp(push.memory->low, low, gone);
}
// book-end: adapt
