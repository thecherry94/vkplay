// Turns one noisy light path per pixel into a calm picture (base/denoiser.h).
// Two sources of more samples: earlier frames, which showed the same places,
// and neighbouring pixels on the same surface. The first cost nothing but
// must be recognised as still right; the second blur, so they are used only
// as far as the noise demands.
//
//   cs_accumulate   adds this frame to the mean of the earlier ones
//   cs_repair       old light that no longer fits; places without a past; how noisy is it?
//   cs_filter       averages neighbours, several times with growing distance
//   cs_sun          the same in small for the edge of soft shadows
//
// Sources: Schied et al. 2017, "Spatiotemporal Variance-Guided Filtering"
// (SVGF: the overall plan); Dammertz et al. 2010, "Edge-Avoiding A-Trous
// Wavelet Transform"; Zhdan 2021, "ReBLUR: A Hierarchical Recurrent Denoiser"
// (following mirrored things by their distance, repairing short histories, a
// second, faster mean against lag).
import gbuffer;
import half_float;
import mirror_image;
import mirrors;
import pbr;

// Must match DenoiseFrame in denoiser.cpp.
struct DenoiseFrame {
    ViewRays view, previous;
    float4 moved;               // xyz: camera position now minus before; w: 1 = other things move too
    float4 jitter;              // xy: of this frame, zw: of the previous one; pixels
    uint4 options;              // x: 1 = there is a past, y: most frames in a mean, z: deliberate mistake, w: DenoiseStage bits
    float4 strength;            // x: how unlike a neighbour may be, in standard deviations; y: the same for old light; z: tangent of the sun's angular radius, 0: a point; w: mirrors are looked through
};
struct Push {
    DenoiseFrame* frame;
    int spacing;                // cs_filter: distance between the pixels it reads
};
[[vk::push_constant]] ConstantBuffer<Push> push;

// Bindings 0 to 5 are the G-buffer's; passes that need nothing else of it
// read the triangles' normals directly. Colours are light without material.
[[vk::binding(3, 1)]] Texture2D<float2> plane_image;
[[vk::binding(6, 1)]] Texture2D<float2> motion_image;
[[vk::binding(7, 1)]] Texture2D<float4> noisy_diffuse;
[[vk::binding(8, 1)]] Texture2D<float4> noisy_specular;
[[vk::binding(9, 1)]] Texture2D<float> noisy_sun;            // 1, or minus the distance of what is in the way
[[vk::binding(10, 1)]] Texture2D<float4> guide;             // normal (octahedral), roughness, distance along the viewing direction; 0 = sky
[[vk::binding(11, 1)]] Texture2D<float4> in_diffuse;        // rgb; a: number of frames, or, in cs_filter, variance
[[vk::binding(12, 1)]] Texture2D<float4> in_specular;       // the same
[[vk::binding(13, 1)]] Texture2D<float4> in_spread;         // variance of a single frame's diffuse, specular brightness; z: closeness of what is mirrored; w: mean diffuse brightness
[[vk::binding(14, 1)]] Texture2D<float4> in_quick;          // brightness, diffuse and specular, over few frames; z: share of the sun; w: mean specular brightness
[[vk::binding(15, 1)]] Texture2D<float4> past_guide;        // the same five as the previous frame left them
[[vk::binding(16, 1)]] Texture2D<float4> past_diffuse;
[[vk::binding(17, 1)]] Texture2D<float4> past_specular;
[[vk::binding(18, 1)]] Texture2D<float4> past_spread;
[[vk::binding(19, 1)]] Texture2D<float4> past_quick;
[[vk::binding(20, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> out_guide;
[[vk::binding(21, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> out_diffuse;
[[vk::binding(22, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> out_specular;
[[vk::binding(23, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> out_spread;
[[vk::binding(24, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> out_quick;
[[vk::binding(25, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> keep_diffuse;     // cs_repair: for the next frame
[[vk::binding(26, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> keep_specular;
[[vk::binding(27, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> out_sun;
// Of smooth surfaces, what is seen in them (LightSignals in realtime_paths.h):
// their specular light is that of the mirrored surface, and is followed and
// filtered along that one.
[[vk::binding(28, 1)]] Texture2D<float4> mirror_place;
[[vk::binding(29, 1)]] Texture2D<float4> mirror_normals;
[[vk::binding(30, 1)]] Texture2D<float4> past_mirror_place;
[[vk::binding(31, 1)]] Texture2D<float4> past_mirror_normals;
// How far the point has come by itself, in metres; only if things move. For
// cs_accumulate alone, which does not read in_quick: a set like this one can
// be relied on to hold 32 images, and no more.
[[vk::binding(14, 1)]] Texture2D<float4> moved_image;
// The same for what is seen in a smooth surface, in place of in_spread.
[[vk::binding(13, 1)]] Texture2D<float4> mirror_came;

// Must match DenoiseStage in denoiser.h.
static const uint kRepairShort = 2, kAntiLag = 4, kMirrorMotion = 8, kByPixel = 16, kSharpPast = 32;
// Deliberate mistakes (--set break=N); 66 is made in model_scene.cpp.
static const uint kMotionBackwards = 64, kNeverRejected = 65, kWeightsNotSummed = 67, kEdgesIgnored = 68, kFixedShare = 69,
                  kEdgeWidthUnknown = 70, kKindsMixed = 71, kMovementIgnored = 106, kMirroredStill = 172, kMirroredFlat = 173, kRimFollowed = 175,
                  kPictureSticks = 196;     // what a pane mirrors is looked for where the pane was

static const float kQuickFrames = 6;        // in the fast mean
static const float kPull = 0.2;             // of the way from the slow mean to the fast one, per frame
static const float kSunFrames = 24;
static const float kShortHistory = 4;       // frames; with fewer, neighbours have to help
static const float kNothingMirrored = 50000;     // metres; further away is the sky
static const float kRim = 0.35;            // cosine of the angle at which a mirrored thing is seen
static const float kMost = 65000;           // nearly the largest 16-bit float

float brightness(float3 c) { return dot(c, float3(0.2126, 0.7152, 0.0722)); }

// NaN, negative and infinite values end here: a comparison with NaN is false.
float3 plain_numbers(float3 c) { return select(c > 0, min(c, kMost), float3(0)); }
float4 plain_numbers(float4 c) { return select(c > 0, min(c, kMost), float4(0)); }

bool inside(int2 p) { return all(p >= 0) && all(p < int2(push.frame->view.size.xy)); }

// The visible point of a pixel, relative to its camera.
float3 point_at(int2 pixel, float distance_ahead, ViewRays view)
{
    return view_ray(uint2(pixel), view) * distance_ahead;
}

// ---- Earlier frames -----------------------------------------------------------

// book-begin: same-surface
// Which of the four pixels around a place in the previous picture showed the
// surface seen now? They must lie in its plane and face the same way. The
// weights of the others are 0, and all four then no longer add up to 1.
// `point`: relative to the previous camera.
float4 past_weights(float2 place, out int2 corner, float3 point, float3 plane, float3 normal, float alike)
{
    const float2 from = place - 0.5, low = floor(from), part = from - low;
    corner = 0;
    if (!(all(abs(from) < 30000))) return 0;            // also false for NaN
    corner = int2(low);
    float4 weights = float4((1 - part.x) * (1 - part.y), part.x * (1 - part.y), (1 - part.x) * part.y, part.x * part.y);
    const float tolerance = 0.01 * length(point);
    for (int i = 0; i < 4; ++i) {
        const int2 at = corner + int2(i & 1, i >> 1);
        if (!inside(at)) {
            weights[i] = 0;
            continue;
        }
        if (push.frame->options.z == kNeverRejected) continue;
        const float4 there = past_guide.Load(int3(at, 0));
        const bool same = there.w > 0 && abs(dot(plane, point_at(at, there.w, push.frame->previous) - point)) < tolerance &&
                          dot(oct_decode(there.xy), normal) > alike;
        if (!same) weights[i] = 0;
    }
    return weights;
}
// book-end: same-surface

// Roughness as in the guide: kPaneThere stands for a pane before the surface, whose
// mirror picture is in the pixel then. strength.w: 1: mirrors and panes, 0.5: only panes.
static const float kPaneThere = -1;
bool looks_through(float roughness) { return roughness < 0 || (push.frame->strength.w >= 1 && is_mirror(roughness)); }

// book-begin: own-kind
// Specular light means two things: that of the surface, or, on a mirror, the
// light that falls on what is seen in it. At the edge of a puddle both stand
// side by side, and must not be mixed: only weights of pixels that were of
// the same kind stay. With them come some that blend_past reads further out.
// alike: all of them were.
float4 own_kind(int2 corner, float4 weights, bool mirror, out bool alike)
{
    alike = true;
    if (push.frame->strength.w <= 0 || push.frame->options.z == kKindsMixed) return weights;
    for (int i = 0; i < 16; ++i) {
        const int2 step = int2(i & 3, i >> 2);
        const bool outer_x = step.x == 0 || step.x == 3, outer_y = step.y == 0 || step.y == 3;
        if (outer_x && outer_y) continue;
        const int2 at = corner - 1 + step;
        if (!inside(at)) continue;
        const float4 there = past_guide.Load(int3(at, 0));
        if (there.w <= 0 || looks_through(there.z) == mirror) continue;
        alike = false;
        if (!outer_x && !outer_y) weights[(step.y - 1) * 2 + step.x - 1] = 0;
    }
    const float sum = dot(weights, 1);
    return sum > 0.05 ? weights / sum : float4(0);
}
// book-end: own-kind

// The same for a surface seen in a mirror: `point` (relative to the previous
// camera) and `plane` are its own.
float4 past_mirror_weights(float2 place, out int2 corner, float3 point, float3 plane, float3 normal, float way)
{
    const float2 from = place - 0.5, low = floor(from), part = from - low;
    corner = 0;
    if (!(all(abs(from) < 30000))) return 0;
    corner = int2(low);
    float4 weights = float4((1 - part.x) * (1 - part.y), part.x * (1 - part.y), (1 - part.x) * part.y, part.x * part.y);
    for (int i = 0; i < 4; ++i) {
        const int2 at = corner + int2(i & 1, i >> 1);
        bool same = false;
        if (inside(at)) {
            const float4 there = past_mirror_place.Load(int3(at, 0));
            same = there.w > 0 && there.w < kNothingMirrored && abs(dot(plane, there.xyz - point)) < 0.01 * way &&
                   dot(oct_decode(past_mirror_normals.Load(int3(at, 0)).xy), normal) > 0.7;
        }
        if (!same) weights[i] = 0;
    }
    return weights;
}

float4 blend(Texture2D<float4> image, int2 corner, float4 weights)
{
    float4 sum = 0;
    for (int i = 0; i < 4; ++i) {
        if (weights[i] > 0) sum += weights[i] * image.Load(int3(corner + int2(i & 1, i >> 1), 0));
    }
    return sum;
}

// Reading between pixels with straight lines blurs a little, and a history
// that is read again in every frame blurs a little more each time. Curves
// through four pixels (Catmull and Rom) keep edges. Only where all of the
// inner four show the surface, and all are `alike` (own_kind).
float4 blend_past(Texture2D<float4> image, float2 place, int2 corner, float4 weights, bool alike)
{
    const float4 straight = blend(image, corner, weights);
    if (!alike || (push.frame->options.w & kSharpPast) == 0 || any(weights <= 0) || !inside(corner - 1) || !inside(corner + 2)) return straight;
    const float2 t = place - 0.5 - floor(place - 0.5);
    const float2 w0 = t * (-0.5 + t * (1 - 0.5 * t)), w1 = 1 + t * t * (-2.5 + 1.5 * t), w2 = t * (0.5 + t * (2 - 1.5 * t)),
                 w3 = t * t * (-0.5 + 0.5 * t);
    const float x[4] = {w0.x, w1.x, w2.x, w3.x}, y[4] = {w0.y, w1.y, w2.y, w3.y};
    float4 sum = 0, least = kMost, greatest = 0;
    float total = 0;
    for (int i = 0; i < 16; ++i) {
        const int2 step = int2(i & 3, i >> 2);
        const bool outer_x = step.x == 0 || step.x == 3, outer_y = step.y == 0 || step.y == 3;
        if (outer_x && outer_y) continue;       // the corners weigh next to nothing
        const float4 there = image.Load(int3(corner - 1 + step, 0));
        const float w = x[step.x] * y[step.y];
        sum += w * there;
        total += w;
        least = min(least, there);
        greatest = max(greatest, there);
    }
    return float4(clamp(sum / total, least, greatest).rgb, straight.a);
}

// Where a point (relative to the previous camera) was on the previous picture.
float2 place_before(float3 point, ViewRays view)
{
    const float ahead = dot(point, view.ahead.xyz);
    if (!(ahead > 0)) return -1e6;
    const float3 off = point / ahead - view.forward.xyz;
    const float2 at = float2(dot(off, view.right.xyz) / dot(view.right.xyz, view.right.xyz),
                             dot(off, view.down.xyz) / dot(view.down.xyz, view.down.xyz));
    return (at + 1) * 0.5 * float2(view.size.xy);
}

// book-begin: running-mean
// One more number for a mean of `count` numbers so far, and for the spread of
// the single numbers around it. Counting makes it the exact mean of all
// frames; once the count stops growing, old frames fade.
void add_to_mean(inout float3 mean, inout float variance, float count, float3 now)
{
    const float share = 1 / (count + 1);
    const float off = brightness(now) - brightness(mean);
    variance = (1 - share) * (variance + share * off * off);
    mean = lerp(mean, now, share);
}
// book-end: running-mean

// book-begin: half-shadow
// How many pixels wide the edge of a shadow is: the sun is a disc, and seen
// past the edge of a thing `far` metres away it disappears bit by bit over
// 2 * far * (its radius) metres.
float half_shadow(float far, float ahead)
{
    const float pixel_size = 2 * length(push.frame->view.down.xyz) / push.frame->view.size.y * ahead;
    return push.frame->options.z == kEdgeWidthUnknown ? 100 : 2 * far * push.frame->strength.z / pixel_size;
}
// book-end: half-shadow

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_accumulate(uint3 id : SV_DispatchThreadID)
{
    DenoiseFrame* f = push.frame;
    const uint2 pixel = id.xy;
    if (any(pixel >= f->view.size.xy)) return;
    const int3 here = int3(int2(pixel), 0);
    const GSurface g = load_surface(pixel, f->view);
    if (!g.exists) {
        out_guide[pixel] = 0;
        out_diffuse[pixel] = 0;
        out_specular[pixel] = 0;
        out_spread[pixel] = 0;
        out_quick[pixel] = 0;
        return;
    }
    const float3 point = g.position - f->view.camera.xyz;
    // The mirror stands where the surface is, or a pane does in front of it, `glass` metres away.
    const float glass = max(-noisy_specular.Load(here).a, 0);
    const float3 mirror_point = glass > 0 ? normalize(point) * glass : point;
    const float roughness = glass > 0 ? kPaneThere : g.surface.roughness, ahead = dot(point, f->view.ahead.xyz);
    const uint mistake = f->options.z;
    out_guide[pixel] = float4(oct_encode(g.surface.n), roughness, min(ahead, kMost));

    const float3 now_diffuse = plain_numbers(noisy_diffuse.Load(here).rgb);
    const float4 now_specular = plain_numbers(noisy_specular.Load(here));
    const float now_sun = saturate(noisy_sun.Load(here));
    float4 diffuse = 0, specular = 0, spread = 0, quick = 0;   // alpha of the colours: number of frames
    const float most = max(float(f->options.y), 1);

    if (f->options.x != 0) {
        float2 motion = motion_image.Load(here);
        if (mistake == kMotionBackwards) motion = -motion;
        const bool by_pixel = (f->options.w & kByPixel) != 0, mirror = looks_through(roughness);
        const float2 place = float2(pixel) + 0.5 + motion + (by_pixel ? float2(0) : f->jitter.zw - f->jitter.xy);
        const float3 came = f->moved.w != 0 && mistake != kMovementIgnored ? moved_image.Load(here).xyz : 0;
        const float3 before = point + f->moved.xyz - came;     // the same point from the camera's previous position
        int2 corner;
        float4 weights = past_weights(place, corner, before, g.geometric_normal, g.surface.n, 0.7);
        float sum = dot(weights, 1);
        if (sum > 0.05) {
            weights /= sum;
            bool alike;
            const float4 kin = own_kind(corner, weights, mirror, alike);
            diffuse = blend_past(past_diffuse, place, corner, weights, true);
            specular = blend_past(past_specular, place, corner, kin, alike);
            spread = blend(past_spread, corner, weights);
            quick = blend_past(past_quick, place, corner, weights, alike);
            if (!alike) {
                spread.yz = blend(past_spread, corner, kin).yz;
                quick.yw = blend(past_quick, corner, kin).yw;
            }
        }

        // book-begin: mirror-history
        // In a mirror stands another surface. Its light is found again where
        // its image was: as far behind the mirror as it is in front. Waves
        // move that place a little, but not the surface: it is recognised by
        // where it is in the world, like one seen directly.
        // A mirror that moves takes its picture along twice as far, but only
        // towards or away from its surface: along it, nothing changes.
        const float4 mirrored = mirror ? mirror_place.Load(here) : float4(0);
        float3 mirror_normal = g.surface.n;
        // A pane faces halfway between the eye and what is seen in it. Whether it
        // moves by itself is not told: its picture then lags behind.
        if (glass > 0) mirror_normal = normalize(normalize(mirrored.xyz - mirror_point) - normalize(point));
        const float3 image_came = glass > 0 ? 0 : 2 * dot(came, mirror_normal) * mirror_normal;
        if (mirror) {
            specular = 0;
            spread.y = 0;
            quick.yw = 0;
        }
        if (mirrored.w > 0 && mirrored.w < kNothingMirrored) {
            const float4 facing = mirror_normals.Load(here);
            float3 thing_came = f->moved.w != 0 && mistake != kMovementIgnored && mistake != kMirroredStill ? mirror_came.Load(here).xyz : 0;
            // Except at its rim. Seen at a flat angle most things shine, and that
            // light stays at the rim while the thing moves on below it.
            if (abs(dot(oct_decode(facing.xy), normalize(mirror_point - mirrored.xyz))) < kRim && mistake != kRimFollowed) thing_came = 0;
            const bool goes = any(thing_came != 0);
            // The thing itself has come some way. Its image did the same,
            // mirrored, and as much smaller as a ball shows the world. How much
            // that is, the surface tells along the way that the image takes
            // over it; were it flat, the image would come from `flat`.
            float2 along = motion;
            const float3 image_way = reflect(thing_came, mirror_normal);
            if (goes) {
                const float3 flat = mirror_point + normalize(point) * mirrored.w + f->moved.xyz - image_came - image_way;
                along = place_before(flat, f->previous) - (float2(pixel) + 0.5);
            }
            const float curvature = glass > 0 || (goes && mistake == kMirroredFlat) ? 0 : max(curvature_along(int2(pixel), along, f->view), 0);
            const float behind = mirrored.w / (1 + 2 * curvature * mirrored.w);
            float3 image = mirror_point + normalize(point) * (glass > 0 && mistake == kPictureSticks ? 0 : behind) + f->moved.xyz - image_came, seen = mirrored.xyz + f->moved.xyz;
            if (goes) {
                image -= image_way * (behind / mirrored.w);
                seen -= thing_came;
            }
            const float2 shift = by_pixel ? f->jitter.xy - f->jitter.zw : float2(0);
            const float2 image_place = place_before(image, f->previous) + shift;
            const float2 places[2] = {image_place, glass > 0 ? place_before(mirror_point + f->moved.xyz, f->previous) + shift : place};
            for (int i = 0; i < 2; ++i) {
                int2 image_corner;
                float4 w = past_mirror_weights(places[i], image_corner, seen, oct_decode(facing.zw), oct_decode(facing.xy), length(mirror_point) + mirrored.w);
                const float total = dot(w, 1);
                if (!(total > 0.05)) continue;
                bool alike;
                w = own_kind(image_corner, w / total, true, alike);
                specular = blend_past(past_specular, places[i], image_corner, w, alike);
                spread.y = blend(past_spread, image_corner, w).y;
                quick.y = blend(past_quick, image_corner, w).y;
                break;
            }
        }
        // book-end: mirror-history

        // book-begin: mirror-motion
        // What a smooth surface mirrors does not move with the surface. It
        // lies as far behind it as the thing is in front, and the place to
        // look at is where that point was. A ball shows the world small and
        // close behind its surface: the mirror equation, 1/image = 1/thing +
        // 2/radius. Rough surfaces blur the mirrored picture until it sticks
        // to them.
        if (!mirror && (f->options.w & kMirrorMotion) != 0 && specular.a > 0) {
            const float closeness = spread.z > 0 ? spread.z : now_specular.a > 0 ? 1 / (1 + now_specular.a) : 1;
            const float thing = min(1 / max(closeness, 1e-4) - 1, 10000);
            // Hollow mirrors can turn the image around; those are taken as flat.
            const float curvature = max(curvature_along(int2(pixel), motion, f->view), 0);
            const float behind = thing / (1 + 2 * curvature * thing);
            const float share = image_share(roughness);
            const float3 seen_came = lerp(came, image_came, share);
            const float2 image_place = place_before(point + normalize(point) * (behind * share) + f->moved.xyz - seen_came, f->previous) + (by_pixel ? f->jitter.xy - f->jitter.zw : float2(0));
            const float apart = length(image_place - place);
            if (apart > 0.05) {
                int2 image_corner;
                float4 image_weights = past_weights(image_place, image_corner, before, g.geometric_normal, g.surface.n, lerp(0.95, 0.7, roughness));
                const float image_sum = dot(image_weights, 1);
                if (image_sum > 0.05) {
                    bool alike;
                    image_weights = own_kind(image_corner, image_weights / image_sum, false, alike);
                    specular = blend_past(past_specular, image_place, image_corner, image_weights, alike);
                    const float4 image_spread = blend(past_spread, image_corner, image_weights);
                    spread.yz = image_spread.yz;
                    quick.y = blend(past_quick, image_corner, image_weights).y;
                } else {
                    specular.a = min(specular.a, 2);
                }
                // On curved surfaces the image lies elsewhere. Trust less the more it matters.
                specular.a = min(specular.a, max(most / (1 + 0.5 * share * apart), 4));
            }
        }
        // book-end: mirror-motion
    }

    // A shadow that has moved on leaves only sun or only shade around here.
    // And an edge that is sharp anyway needs no mean of many frames, which
    // would only smear it.
    float sun_frames = kSunFrames;
    if (f->strength.z > 0 && diffuse.a > 0) {
        float least = 1, greatest = 0, far = 0, blocked = 0;
        for (int y = -2; y <= 2; ++y) {
            for (int x = -2; x <= 2; ++x) {
                const int2 at = int2(pixel) + int2(x, y);
                if (!inside(at)) continue;
                const float s = noisy_sun.Load(int3(at, 0));
                least = min(least, saturate(s));
                greatest = max(greatest, saturate(s));
                if (s <= 0) {
                    far -= s;
                    blocked += 1;
                }
            }
        }
        quick.z = clamp(quick.z, least, greatest);
        if (blocked > 0) sun_frames = clamp(4 * half_shadow(far / blocked, ahead), 1, kSunFrames);
    }

    const bool fixed_share = mistake == kFixedShare;            // 10 % new light, also in the first frames
    const float diffuse_count = fixed_share ? 9 : min(diffuse.a, most - 1), specular_count = fixed_share ? 9 : min(specular.a, most - 1);
    add_to_mean(diffuse.rgb, spread.x, diffuse_count, now_diffuse);
    add_to_mean(specular.rgb, spread.y, specular_count, now_specular.rgb);
    diffuse.a = diffuse_count + 1;
    specular.a = specular_count + 1;
    if (now_specular.a > 0) spread.z = spread.z > 0 ? lerp(spread.z, 1 / (1 + now_specular.a), max(1 / specular.a, 0.1)) : 1 / (1 + now_specular.a);
    quick.x = lerp(quick.x, brightness(now_diffuse), 1 / min(diffuse.a, kQuickFrames));
    quick.y = lerp(quick.y, brightness(now_specular.rgb), 1 / min(specular.a, kQuickFrames));
    quick.z = lerp(quick.z, now_sun, 1 / min(diffuse.a, sun_frames));
    spread.w = brightness(diffuse.rgb);
    quick.w = brightness(specular.rgb);

    out_diffuse[pixel] = round_to_half(diffuse);
    out_specular[pixel] = round_to_half(specular);
    out_spread[pixel] = round_to_half(min(spread, kMost));
    out_quick[pixel] = round_to_half(quick);
}

// ---- Neighbours -----------------------------------------------------------------

struct Centre {
    float3 point, plane, normal;    // point relative to the camera
    float roughness, ahead;
    float4 mirrored;                // as in mirror_place; w is 0 if it is no mirror
    float3 mirrored_plane, mirrored_normal;
};

Centre centre_at(uint2 pixel, float4 here)
{
    Centre c;
    c.point = point_at(int2(pixel), here.w, push.frame->view);
    c.plane = oct_decode(plane_image.Load(int3(int2(pixel), 0)));
    c.normal = oct_decode(here.xy);
    c.roughness = here.z;
    c.ahead = here.w;
    c.mirrored = looks_through(here.z) ? mirror_place.Load(int3(int2(pixel), 0)) : float4(0);
    const float4 facing = c.mirrored.w > 0 ? mirror_normals.Load(int3(int2(pixel), 0)) : float4(0);
    c.mirrored_plane = oct_decode(facing.zw);
    c.mirrored_normal = oct_decode(facing.xy);
    return c;
}

// book-begin: edges
// How much a neighbour has to do with this pixel: x for diffuse, y for
// specular light. It should lie in the same plane (corners, steps) and face
// the same way (bends, normal maps). Mirrored light changes faster with the
// direction the smoother the surface is.
float2 likeness(Centre c, int2 at, float4 there)
{
    if (there.w <= 0) return 0;
    if (push.frame->options.z == kEdgesIgnored) return 1;
    const float off_plane = abs(dot(c.plane, point_at(at, there.w, push.frame->view) - c.point)) / (0.004 * c.ahead);
    const float turned = 1 - saturate(dot(c.normal, oct_decode(there.xy)));     // about half the angle squared
    if (looks_through(there.z) != (c.mirrored.w > 0)) return float2(exp(-off_plane - turned * 40), 0);
    if (c.mirrored.w > 0) {
        // Two surfaces seen in a mirror are compared where they really are.
        const float4 mirrored = mirror_place.Load(int3(at, 0));
        float alike = 0;
        if (max(mirrored.w, c.mirrored.w) < kNothingMirrored) {
            const float off = abs(dot(c.mirrored_plane, mirrored.xyz - c.mirrored.xyz)) / (0.004 * (c.ahead + c.mirrored.w));
            alike = exp(-off - 40 * (1 - saturate(dot(c.mirrored_normal, oct_decode(mirror_normals.Load(int3(at, 0)).xy)))));
        }
        return float2(exp(-off_plane - turned * 40), alike);
    }
    const float lobe = 0.02 + 0.5 * c.roughness * c.roughness;
    const float other_material = abs(there.z - c.roughness) * 12;
    return float2(exp(-off_plane - turned * 40), exp(-off_plane - turned / (lobe * lobe) * 0.5 - other_material));
}
// book-end: edges

// book-begin: mirror-reach
// How many pixels wide a rough mirror blurs what it shows: the spread of its
// directions times the way to the mirrored thing, as seen from the camera.
// Averaging within less than that loses nothing that is there.
float mirror_reach(Centre c, float closeness)
{
    if (c.mirrored.w > 0) return 1000;      // as far as the mirrored surface is the same
    const float behind = 1 / max(closeness, 1e-4) - 1;
    const float pixel_size = 2 * length(push.frame->view.down.xyz) / push.frame->view.size.y;
    return 0.6 * ggx_alpha(c.roughness) * behind / ((c.ahead + behind) * pixel_size);
}
// book-end: mirror-reach

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_repair(uint3 id : SV_DispatchThreadID)
{
    DenoiseFrame* f = push.frame;
    const uint2 pixel = id.xy;
    if (any(pixel >= f->view.size.xy)) return;
    const int3 here = int3(int2(pixel), 0);
    const float4 about = guide.Load(here);
    float4 diffuse = in_diffuse.Load(here), specular = in_specular.Load(here);
    if (about.w <= 0) {
        keep_diffuse[pixel] = 0;
        keep_specular[pixel] = 0;
        out_diffuse[pixel] = 0;
        out_specular[pixel] = 0;
        return;
    }
    const Centre c = centre_at(pixel, about);

    // Around this pixel: how the fast mean scatters, how single frames did
    // over time, and by how much the slow mean is ahead of the fast one.
    float2 mean = 0, square = 0, spread = 0, lead = 0, lead_square = 0, weight = 0, weight_square = 0;
    for (int y = -2; y <= 2; ++y) {
        for (int x = -2; x <= 2; ++x) {
            const int2 at = int2(pixel) + int2(x, y);
            if (!inside(at)) continue;
            const float2 w = likeness(c, at, guide.Load(int3(at, 0)));
            const float4 there = in_spread.Load(int3(at, 0)), quick = in_quick.Load(int3(at, 0));
            const float2 ahead = float2(there.w, quick.w) - quick.xy;
            mean += w * quick.xy;
            square += w * quick.xy * quick.xy;
            spread += w * there.xy;
            lead += w * ahead;
            lead_square += w * ahead * ahead;
            weight += w;
            weight_square += w * w;
        }
    }
    // The pixel itself always counts 1, so nothing is divided by 0.
    weight = max(weight, 1e-6);
    mean /= weight;
    square = max(square / weight - mean * mean, 0);
    // A pixel that a rare, bright path has hit is far noisier than those around
    // it. It has to know, or it stays alone with its light: a white dot.
    spread = max(spread / weight, in_spread.Load(here).xy);
    lead /= weight;
    lead_square = max(lead_square / weight - lead * lead, 0);

    // book-begin: anti-lag
    // Light changes: a lamp goes out, the sun moves. The slow mean would show
    // the old light for half a second. The fast mean knows better but is
    // noisy; only many pixels together can tell a change from chance. If the
    // two means differ around here by more than their scatter explains, the
    // slow one is brought to the level of the fast one, and remembers fewer
    // frames, so that it learns faster.
    // Light that glides, of a lamp in the wind, changes too little per frame
    // to be certain, and would be a third of a second late. So where things
    // move, the slow one is also pulled gently towards the fast one, before
    // anything is certain. Chance pulls it to and fro, a real change always
    // the same way.
    if ((f->options.w & kAntiLag) != 0) {
        const float2 chance = sqrt(lead_square * weight_square) / weight + 0.02 * mean + 1e-5;
        const float2 certain = saturate(abs(lead) / (f->strength.y * chance) - 1);
        const bool gliding = f->moved.w != 0 && f->options.z != kMovementIgnored;
        const float2 changed = gliding ? max(certain, kPull * saturate(abs(lead) / (2 * chance))) : certain;
        const float2 level = mean / max(mean + lead, 1e-6);
        if (diffuse.a > kQuickFrames) {
            diffuse.rgb *= lerp(1, level.x, changed.x);
            diffuse.a = lerp(diffuse.a, kQuickFrames, certain.x);
        }
        if (specular.a > kQuickFrames) {
            specular.rgb *= lerp(1, level.y, changed.y);
            specular.a = lerp(specular.a, kQuickFrames, certain.y);
        }
    }
    // book-end: anti-lag
    keep_diffuse[pixel] = round_to_half(diffuse);
    keep_specular[pixel] = round_to_half(specular);

    // book-begin: short-history
    // What has just come into view has one frame, and one frame is mostly
    // noise. A coarse grid of neighbours stands in until there are more. Only
    // in this frame's picture: kept, the blur would stay for many frames.
    const float shortest = min(diffuse.a, specular.a);
    if (shortest < kShortHistory && (f->options.w & kRepairShort) != 0) {
        const int spacing = int(5 - shortest);      // 4, 3, 2 pixels
        const float reach = max(mirror_reach(c, in_spread.Load(here).z), 1);
        float3 diffuse_sum = diffuse.rgb * diffuse.a, specular_sum = specular.rgb * specular.a;
        float2 total = float2(diffuse.a, specular.a);
        for (int y = -2; y <= 2; ++y) {
            for (int x = -2; x <= 2; ++x) {
                const int2 at = int2(pixel) + spacing * int2(x, y);
                if ((x == 0 && y == 0) || !inside(at)) continue;
                const float4 d = in_diffuse.Load(int3(at, 0)), s = in_specular.Load(int3(at, 0));
                const float far = length(float2(x, y)) * spacing / reach;
                const float2 w = likeness(c, at, guide.Load(int3(at, 0))) * float2(d.a, s.a * exp(-far * far));
                diffuse_sum += w.x * d.rgb;
                specular_sum += w.y * s.rgb;
                total += w;
            }
        }
        if (diffuse.a < kShortHistory) diffuse.rgb = diffuse_sum / total.x;
        if (specular.a < kShortHistory) specular.rgb = specular_sum / total.y;
    }
    // The spread over time says nothing yet; the one between neighbours does.
    if (shortest < kShortHistory) spread = max(spread, square);
    // book-end: short-history

    // The mean of n numbers scatters by 1/n of their own variance.
    out_diffuse[pixel] = round_to_half(float4(diffuse.rgb, min(spread.x / diffuse.a, kMost)));
    out_specular[pixel] = round_to_half(float4(specular.rgb, min(spread.y / specular.a, kMost)));
}

// book-begin: a-trous
// Nine pixels: this one and eight around it, `spacing` pixels away. Run again
// with twice the spacing, it reaches twice as far for the same price: "with
// holes", in French. A neighbour counts less the more it differs, measured by
// how much noise is left; where there is none, nothing is blurred. The weights
// are divided by their sum, so that light is neither made nor lost.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_filter(uint3 id : SV_DispatchThreadID)
{
    DenoiseFrame* f = push.frame;
    const uint2 pixel = id.xy;
    if (any(pixel >= f->view.size.xy)) return;
    const int3 here = int3(int2(pixel), 0);
    const float4 about = guide.Load(here), diffuse = in_diffuse.Load(here), specular = in_specular.Load(here);
    if (about.w <= 0) {
        out_diffuse[pixel] = 0;
        out_specular[pixel] = 0;
        return;
    }
    const Centre c = centre_at(pixel, about);
    const float2 level = float2(brightness(diffuse.rgb), brightness(specular.rgb));
    const float2 noise = float2(diffuse.a, specular.a);
    const float reach = max(mirror_reach(c, in_spread.Load(here).z), 0.5);

    const float middle = 0.25;
    float4 diffuse_sum = diffuse * float2(middle, middle * middle).xxxy, specular_sum = specular * float2(middle, middle * middle).xxxy;
    float2 total = middle;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const int2 at = int2(pixel) + push.spacing * int2(x, y);
            if ((x == 0 && y == 0) || !inside(at)) continue;
            const float4 d = in_diffuse.Load(int3(at, 0)), s = in_specular.Load(int3(at, 0));
            const float far = length(float2(x, y)) * push.spacing / reach;
            float2 w = likeness(c, at, guide.Load(int3(at, 0))) * (x == 0 || y == 0 ? 0.125 : 0.0625);
            // The noise of both, so that each pixel means as much to the other:
            // bright places, which are noisier, would lose light to dark ones.
            const float2 there = float2(brightness(d.rgb), brightness(s.rgb));
            const float2 allowed = f->strength.x * sqrt(0.5 * (noise + float2(d.a, s.a))) + 1e-3 * (level + there) + 1e-6;
            w *= exp(-abs(there - level) / allowed) * float2(1, exp(-far * far));
            diffuse_sum += d * float2(w.x, w.x * w.x).xxxy;
            specular_sum += s * float2(w.y, w.y * w.y).xxxy;
            total += w;
        }
    }
    if (f->options.z == kWeightsNotSummed) total = 1;
    out_diffuse[pixel] = round_to_half(diffuse_sum / float2(total.x, total.x * total.x).xxxy);
    out_specular[pixel] = round_to_half(specular_sum / float2(total.y, total.y * total.y).xxxy);
}
// book-end: a-trous

// The half-shadow of a sun with a size. Full light and full shade are already
// exact; only pixels in between, whose mean of 0s and 1s still scatters, are
// averaged with like ones.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_sun(uint3 id : SV_DispatchThreadID)
{
    DenoiseFrame* f = push.frame;
    const uint2 pixel = id.xy;
    if (any(pixel >= f->view.size.xy)) return;
    const float4 about = guide.Load(int3(int2(pixel), 0));
    const float2 own = in_quick.Load(int3(int2(pixel), 0)).zw;
    if (about.w <= 0) {
        out_sun[pixel] = 0;
        return;
    }
    const Centre c = centre_at(pixel, about);
    float far = 0, blocked = 0;
    for (int i = 0; i < 25; ++i) {
        const int2 at = int2(pixel) + int2(i % 5 - 2, i / 5 - 2);
        const float s = inside(at) ? noisy_sun.Load(int3(at, 0)) : 1;
        if (s > 0) continue;
        far -= s;
        blocked += 1;
    }
    // Neighbours count as far as the half-shadow reaches.
    const float reach = blocked > 0 ? max(0.35 * half_shadow(far / blocked, about.w), 0.01) : 100;
    // The mean around here, a steadier guess than the pixel's own.
    float values[25], weights[25];
    float mean = 0, weight = 0;
    for (int i = 0; i < 25; ++i) {
        const int2 at = int2(pixel) + int2(i % 5 - 2, i / 5 - 2);
        weights[i] = 0;
        values[i] = 0;
        if (!inside(at)) continue;
        const float2 off = float2(i % 5 - 2, i / 5 - 2) / reach;
        weights[i] = likeness(c, at, guide.Load(int3(at, 0))).x * exp(-0.5 * dot(off, off));
        values[i] = in_quick.Load(int3(at, 0)).z;
        mean += weights[i] * values[i];
        weight += weights[i];
    }
    mean /= max(weight, 1e-6);
    // Zeros and ones with this mean have the variance mean * (1 - mean).
    const float allowed = f->strength.x * sqrt(max(mean * (1 - mean), 0) / max(own.y, 1)) + 1e-3;
    float sum = 0, total = 0;
    for (int i = 0; i < 25; ++i) {
        const float w = weights[i] * exp(-abs(values[i] - own.x) / allowed);
        sum += w * values[i];
        total += w;
    }
    out_sun[pixel] = total > 0 ? sum / total : own.x;
}
