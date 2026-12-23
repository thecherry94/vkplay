// The raincoat of whoever walks through the lane: one formula for its shape,
// strips sewn onto it, and pictures in which every place on it has its own
// spot: how it creases, where it is worn, dry or wet.
//
// The shape has what an outline shows. Folds narrower than a triangle are in
// the pictures, painted from the same places in space, so both fit together.
#include "walker.h"

#include "../paint.h"

#include <cmath>
#include <map>
#include <tuple>

namespace alley {

using glm::vec2, glm::vec3;

vec2 coat_size(float y)
{
    const float down = smooth(1.02f, 0.80f, y), low = std::clamp((0.86f - y) / (0.86f - kHem), 0.0f, 1.0f);
    return glm::mix(vec2(0.186f, 0.142f), vec2(0.212f, 0.176f), down) + vec2(0.056f, 0.100f) * low;
}
float loose_coat(float y) { return smooth(0.90f, 0.68f, y); }
float lower_coat(float y) { return smooth(0.68f, 0.54f, y); }
float corner_share(int corner, vec2 d)
{
    const vec2 own = vec2(corner % 2 ? 1 : -1, corner / 2 ? 1 : -1) * std::sqrt(0.5f);   // x right, y back
    const float c = std::max(glm::dot(own, d), 0.0f);
    return c * c;
}

namespace {

// ---- Shape ------------------------------------------------------------------------

float opening(vec3 p) { return egg(p, {0, 1.572f, -0.115f}, {0.082f, 0.108f, 0.100f}); }   // of the hood; negative: in it

float body(vec3 p)   // without the sleeves
{
    // From the waist down: an oval that gets wider, with folds that get deeper.
    const float around = std::atan2(p.x, p.z), y = std::clamp(p.y, kHem, 1.25f);
    const auto fold = [&](float count, float start) { return 1 - 2 * std::abs(std::sin(0.5f * (count * around + start))); };   // round outside, sharp inside
    const float folds = smooth(1.00f, 0.50f, y) * (0.0130f * fold(7, 0.6f + 0.9f * y) + 0.0075f * fold(12, 2.1f - 1.5f * y)) + 0.004f * smooth(0.97f, 1.0f, y) * fold(9, 1.0f);
    const vec2 size = coat_size(y) + folds - 0.010f * smooth(0.90f, 1.02f, y), flat(p.x, p.z);
    float skirt = (glm::length(flat / size) - 1) * std::min(size.x, size.y);
    skirt = std::max({skirt, p.y - 1.22f, kHem - p.y});
    float d = both(skirt, egg(p, {0, 1.225f, 0.005f}, {0.180f, 0.225f, 0.138f}), 0.06f);
    // Shoulders: wide, a little lower outside, then round.
    d = both(d, capsule({std::abs(p.x), p.y, p.z}, {0, 1.412f, 0.006f}, {0.160f, 1.382f, 0.006f}, 0.060f, 0.055f), 0.045f);
    // The hood: round, with a little point behind.
    d = both(d, capsule(p, {0, 1.40f, 0.022f}, {0, 1.50f, 0.020f}, 0.102f, 0.088f), 0.040f);
    d = both(d, both(egg(p, {0, 1.580f, 0.000f}, {0.118f, 0.138f, 0.138f}), egg(p, {0, 1.605f, 0.080f}, {0.072f, 0.086f, 0.092f}), 0.07f), 0.028f);
    // The belt draws it in behind, and it bags a little above.
    const float behind = smooth(0.02f, 0.10f, p.z);
    d += behind * (0.006f * std::exp(-std::pow((p.y - 1.010f) / 0.026f, 2.0f)) - 0.007f * std::exp(-std::pow((p.y - 1.075f) / 0.035f, 2.0f)));
    return std::max(d, -opening(p));
}

// A sleeve's middle, from the shoulder over the bent elbow to the hand.
struct Sleeve {
    std::vector<vec3> middle;
    std::vector<float> metres;         // along it, 0 at the shoulder
    vec3 across;                       // to one side of the plane it is bent in
    float elbow = 0, end = 0;
};
constexpr float kBefore = 0.075f;      // so much of its picture is for the round end at the shoulder
const Sleeve& sleeve(int side)         // 0 left, 1 right
{
    static const auto make = [](int which) {
        const float s = which ? 1.0f : -1.0f;
        const vec3 a(s * 0.176f, 1.376f, 0.005f), b = kRest[which ? RightHand : LeftHand].at, c = which ? glm::mix(b, kGrip, 0.80f) : kPocket + vec3(0.03f, -0.02f, 0);
        const vec3 upper = glm::normalize(b - a), lower = glm::normalize(c - b), before = b - upper * 0.075f, after = b + lower * 0.075f;
        Sleeve out;
        out.across = glm::normalize(glm::cross(upper, lower));
        for (int i = 0; i <= 12; ++i) out.middle.push_back(glm::mix(a, before, static_cast<float>(i) / 12));
        for (int i = 1; i <= 12; ++i) {
            const float t = static_cast<float>(i) / 12;
            out.middle.push_back(glm::mix(glm::mix(before, b, t), glm::mix(b, after, t), t));
        }
        for (int i = 1; i <= 10; ++i) out.middle.push_back(glm::mix(after, c, static_cast<float>(i) / 10));
        out.metres.push_back(0);
        for (size_t i = 1; i < out.middle.size(); ++i) out.metres.push_back(out.metres.back() + glm::length(out.middle[i] - out.middle[i - 1]));
        out.elbow = out.metres[18], out.end = out.metres.back();
        return out;
    };
    static const Sleeve both_sides[] = {make(0), make(1)};
    return both_sides[side];
}
float sleeve_radius(int side, float metres)
{
    const Sleeve& s = sleeve(side);
    const float thin = glm::mix(0.0630f, 0.0555f, std::clamp(metres / s.end, 0.0f, 1.0f));
    return thin + (side ? 0.007f * smooth(s.end - 0.045f, s.end, metres) : 0.0f);   // the open cuff is wide
}
// Where a point lies on a sleeve: metres along it, the angle around it (0: inside of the elbow), and how far from its cloth.
struct OnSleeve {
    float metres, angle, distance;
};
OnSleeve on_sleeve(int side, vec3 p)
{
    const Sleeve& s = sleeve(side);
    float best = 1e9f, metres = 0;
    vec3 near_by(0), along(0, -1, 0);
    for (size_t i = 0; i + 1 < s.middle.size(); ++i) {
        const vec3 d = s.middle[i + 1] - s.middle[i];
        const float t = std::clamp(glm::dot(p - s.middle[i], d) / glm::dot(d, d), 0.0f, 1.0f);
        const vec3 q = s.middle[i] + d * t;
        if (const float away = glm::length(p - q); away < best) best = away, metres = glm::mix(s.metres[i], s.metres[i + 1], t), near_by = q, along = glm::normalize(d);
    }
    const vec3 inside = glm::cross(s.across, along), out = p - near_by;
    if (metres <= 0) metres = std::clamp(glm::dot(p - s.middle[0], glm::normalize(s.middle[1] - s.middle[0])), -kBefore, 0.0f);
    return {metres, std::atan2(glm::dot(out, s.across), glm::dot(out, inside)), best - sleeve_radius(side, std::max(metres, 0.0f))};
}

float coat(vec3 p)
{
    float d = body(p);
    for (int side = 0; side < 2; ++side) {
        const Sleeve& s = sleeve(side);
        const OnSleeve on = on_sleeve(side, p);
        float cloth = on.distance;
        if (side) cloth = std::max(cloth, glm::dot(p - s.middle.back(), glm::normalize(s.middle.back() - s.middle[s.middle.size() - 2])));   // cut off at the cuff
        // Creases where it bends: deep inside the elbow, none outside.
        const float bend = std::exp(-std::pow((on.metres - s.elbow) / 0.070f, 2.0f)), inside = 0.5f + 0.5f * std::cos(on.angle);
        cloth += bend * inside * (0.003f + 0.0040f * std::sin((on.metres - s.elbow) * 2 * 3.14159f / 0.052f + 0.8f * std::sin(on.angle)));
        cloth += 0.0035f * smooth(0, 0.05f, on.metres) * std::sin(on.metres * 38 + 2 * on.angle + static_cast<float>(side) * 2);
        d = both(d, cloth, 0.022f);
    }
    // Between the shoulders they run down to the belt.
    d += 0.0045f * smooth(1.42f, 1.32f, p.y) * smooth(1.00f, 1.10f, p.y) * std::sin(46 * p.x * (1.9f - p.y) + 1.2f) * smooth(0.02f, 0.10f, std::abs(p.z));
    return d + 0.0055f * noise3(p * vec3(8, 5, 8), 31) + 0.0025f * noise3(p * vec3(19, 9, 19), 32);
}

float first_cloth(const std::function<vec3(float)>& way, float from, float to)   // along a way from outside
{
    const float step = from < to ? 0.0006f : -0.0006f;
    for (float t = from; (to - t) * step > 0; t += step * std::max(1.0f, coat(way(t)) * 0.5f / 0.0006f)) {
        if (coat(way(t)) < 0.0005f) return t;
    }
    return to;
}

// ---- Where everything is in the pictures ------------------------------------------
constexpr int kWide = 2048, kHigh = 1024;
struct Patch {
    int x, y, w, h;
    vec2 at(float u, float v) const   // u, v in 0..1 leave a rim of 4 pixels
    {
        return {(static_cast<float>(x) + 4 + u * static_cast<float>(w - 8)) / kWide, (static_cast<float>(y) + 4 + (1 - v) * static_cast<float>(h - 8)) / kHigh};
    }
};
constexpr Patch kBody{0, 0, 1376, 1024}, kSleeves[] = {{1384, 344, 664, 336}, {1384, 0, 664, 336}};
constexpr Patch kFlap{1384, 688, 380, 216}, kBelt{1384, 912, 380, 50}, kCollar{1384, 968, 664, 56}, kSlit{1772, 688, 72, 270}, kPocketFlap{1852, 688, 196, 90};
constexpr float kPi2 = 6.2831853f, kOver = 0.14f;            // radians that are there twice, where a picture meets itself
constexpr float kLowest = kHem - 0.012f, kTop = 1.745f;
float around_to_u(float angle) { return angle / (kPi2 + 2 * kOver) + 0.5f; }   // -pi .. pi
float u_to_around(float u) { return (u - 0.5f) * (kPi2 + 2 * kOver); }

// Each triangle belongs to the body or to a sleeve, whichever is nearer.
void place_in_pictures(MeshData& m)
{
    MeshData out;
    std::map<std::tuple<uint32_t, int, bool>, uint32_t> known;
    for (size_t i = 0; i < m.indices.size(); i += 3) {
        const vec3 p[] = {m.vertices[m.indices[i]].position, m.vertices[m.indices[i + 1]].position, m.vertices[m.indices[i + 2]].position};
        const vec3 middle = (p[0] + p[1] + p[2]) / 3.0f;
        int chart = 2;
        for (int side = 0; side < 2; ++side) {
            const OnSleeve on = on_sleeve(side, middle);
            if (on.distance < body(middle)) chart = side;
        }
        float angle[3], low = 1e9f, high = -1e9f;
        for (int k = 0; k < 3; ++k) {
            angle[k] = chart == 2 ? std::atan2(p[k].x, p[k].z) : on_sleeve(chart, p[k]).angle;
            low = std::min(low, angle[k]), high = std::max(high, angle[k]);
        }
        for (int k = 0; k < 3; ++k) {
            const bool again = high - low > kPi2 / 2 && angle[k] < 0;
            const auto [it, added] = known.try_emplace({m.indices[i + static_cast<size_t>(k)], chart, again}, static_cast<uint32_t>(out.vertices.size()));
            if (added) {
                Vertex v = m.vertices[m.indices[i + static_cast<size_t>(k)]];
                const float turned = around_to_u(angle[k] + (again ? kPi2 : 0));
                if (chart == 2) v.uv = kBody.at(turned, (p[k].y - kLowest) / (kTop - kLowest));
                else v.uv = kSleeves[chart].at((on_sleeve(chart, p[k]).metres + kBefore) / (sleeve(chart).end + kBefore + 0.01f), turned);
                out.vertices.push_back(v);
            }
            out.indices.push_back(it->second);
        }
    }
    m = out;
}

// ---- The pictures -----------------------------------------------------------------
struct Spot {
    float relief = 0;                  // millimetres
    vec3 tone = vec3(1);               // times the coat's colour
    float roughness = 0.36f;
};
float line(float x, float wide) { return std::exp(-x * x / (wide * wide)); }
float sharp(float x) { return 1 - 2 * std::sqrt(x * x + 0.012f); }   // of noise: soft hills, narrow valleys the other way round
// Two rows of stitches along an edge, `x` metres away from it: the cloth is double as far as the second.
float hem(float x, float wide) { return 0.8f * smooth(wide + 0.004f, wide - 0.001f, x) - 1.0f * line(x - wide + 0.005f, 0.0032f); }
float seam(float x) { return 0.9f * line(x - 0.007f, 0.006f) - 1.4f * line(x, 0.0035f); }

// What every place has: small creases, the weather, wear.
Spot anywhere_on_it(vec3 p, float relief)
{
    Spot s;
    s.relief = relief + 2.4f * sharp(noise3(p * 11.0f, 41)) + 0.9f * sharp(noise3(p * 25.0f, 42));
    s.tone *= 1 + 0.07f * noise3(p * 6.0f, 43) - 0.16f * saturate(-s.relief / 5.0f);
    // The umbrella keeps the shoulders dry; the hem is wet, and water runs down in broad bands.
    const float dry = smooth(1.08f, 1.36f, p.y), wet = smooth(0.80f, 0.42f, p.y);
    s.roughness += 0.10f * dry - 0.07f * wet + 0.06f * noise3(vec3(p.x * 14, p.y * 2.2f, p.z * 14), 44) + 0.03f * noise3(p * 9.0f, 45);
    // Worn at the hem, and splashed.
    const float worn = smooth(kHem + 0.075f, kHem + 0.005f, p.y + 0.020f * noise3(p * 11.0f, 46));
    s.tone = glm::mix(s.tone, s.tone * vec3(0.66f, 0.62f, 0.62f), 0.75f * worn);
    s.tone *= 1 - 0.28f * smooth(0.42f, 0.56f, noise3(p * 48.0f, 47)) * smooth(kHem + 0.24f, kHem + 0.06f, p.y);
    return s;
}

Spot body_spot(vec3 p, float around)
{
    const float y = p.y, across = std::abs(p.x), reach = std::hypot(p.x, p.z);
    const vec3 ring(std::sin(around), 0, std::cos(around));
    float h = 0;
    // Long soft folds in the skirt.
    h += smooth(1.00f, 0.66f, y) * (9.0f * sharp(noise3(vec3(ring.x * 2.3f, y * 0.9f, ring.z * 2.3f), 51)) + 5.0f * sharp(noise3(vec3(ring.x * 4.7f, y * 1.5f, ring.z * 4.7f), 52)));
    // Gathered by the belt, below it and above.
    const float behind = std::exp(-std::pow(around / 0.85f, 2.0f)), pleats = sharp(noise3(vec3(around * 7.5f, y * 2.5f, 3), 53));   // uneven, some long, some short
    const float length = 0.10f + 0.09f * noise3(vec3(around * 5.0f, 0, 9), 58);
    h += behind * pleats * (5.5f * smooth(0.985f - 1.6f * length, 0.965f, y) * smooth(0.998f, 0.975f, y) + 4.0f * smooth(1.035f + length, 1.055f, y) * smooth(1.022f, 1.045f, y));
    // Pressed together at the sides of the waist.
    h += 4.5f * smooth(0.5f, 1.1f, std::abs(around)) * std::exp(-std::pow((y - 1.03f) / 0.085f, 2.0f)) * sharp(noise3(vec3(ring.x * 1.6f, y * 24 + 2.5f * ring.z, ring.z * 1.6f), 54));
    // From the armpits, like rays.
    const vec2 pit(across - 0.158f, y - 1.262f);
    const float from_pit = glm::length(pit);
    const float ray = std::atan2(pit.y, -pit.x);
    h += 6.5f * std::exp(-std::pow(from_pit / 0.115f, 2.0f)) * smooth(0.030f, 0.075f, from_pit) * sharp(noise3(vec3(std::cos(ray) * 2.4f, std::sin(ray) * 2.4f, from_pit * 5 + (p.x > 0 ? 7.0f : 0.0f)), 55));
    // The hood: gathered at the neck, folds over the back of the head.
    h += 5.0f * line(y - 1.485f, 0.036f) * sharp(noise3(vec3(around * 4.2f, y * 5, 1), 56));
    h += 4.0f * smooth(1.50f, 1.56f, y) * sharp(noise3(vec3(p.x * 6, p.y * 11 - p.z * 5, p.z * 5), 57));
    // Seams: behind, at the sides, over the hood; in front it is buttoned.
    if (std::abs(around) < 0.8f) h += (y < 1.40f ? smooth(0.80f, 0.88f, y) : 1.0f) * seam(p.x);
    if (y < 1.20f) h += seam((std::abs(around) - 1.62f) * reach);
    const float front = (kPi2 / 2 - std::abs(around)) * reach;
    if (y < 1.40f) h += hem(front - 0.018f, 0.018f);
    h += hem(y - kHem, 0.030f);
    // Where the sleeves begin.
    const float sleeves = std::min(on_sleeve(0, p).distance, on_sleeve(1, p).distance);
    if (y > 1.15f) h += -1.3f * line(sleeves - 0.004f, 0.0045f) + 0.6f * line(sleeves - 0.013f, 0.007f);
    // The rim of the hood is turned over; inside one sees the other side of the cloth.
    const float rim = opening(p);
    if (p.z < 0) h += hem(rim - 0.004f, 0.020f);
    Spot s = anywhere_on_it(p, h);
    if (p.z < 0.02f && y > 1.44f) {
        const float inside = smooth(0.006f, 0.000f, rim);
        s.tone = glm::mix(s.tone, vec3(0.58f, 0.60f, 0.72f), inside), s.roughness = glm::mix(s.roughness, 0.50f, inside);
    }
    return s;
}

Spot sleeve_spot(int side, float metres, float angle, vec3 p)
{
    const Sleeve& s = sleeve(side);
    const float from_elbow = metres - s.elbow, inside = 0.5f + 0.5f * std::cos(angle), radius = sleeve_radius(side, metres);
    const vec3 ring(std::cos(angle), std::sin(angle), static_cast<float>(side) * 5);
    float h = 0;
    // The elbow: a zigzag of creases inside, long ones pulled over the outside.
    const float zigzag = sharp(noise3(vec3(ring.x * 1.4f, ring.y * 1.4f, from_elbow * 24 + 0.8f * std::sin(2 * angle) + ring.z), 61) + 0.22f * std::sin(from_elbow * kPi2 / 0.055f + 1.2f * std::sin(2 * angle + 0.7f)));
    h += 5.0f * std::exp(-std::pow(from_elbow / 0.080f, 2.0f)) * (0.20f + 0.80f * inside) * zigzag;
    h += 5.0f * sharp(noise3(vec3(ring.x * 1.5f, ring.y * 1.5f, metres * 9 + 0.6f * std::sin(angle)) + vec3(0, 0, ring.z), 62)) * smooth(-0.02f, 0.05f, metres);
    // Pushed together before the hand.
    h += 2.8f * smooth(s.end - 0.14f, s.end - 0.06f, metres) * smooth(s.end - 0.026f, s.end - 0.045f, metres) * sharp(noise3(vec3(ring.x * 1.3f, ring.y * 1.3f, metres * 34 + ring.z), 63));
    // One seam down its back, one at the shoulder, a hem at the cuff.
    h += seam((kPi2 / 2 - std::abs(angle)) * radius);
    const float shoulder = body(p);
    h += -1.3f * line(shoulder - 0.004f, 0.0045f) + 0.6f * line(shoulder - 0.013f, 0.007f);
    if (side) h += hem(s.end - metres, 0.024f);
    return anywhere_on_it(p, h);
}

// A sewn-on strip: stitched along those of its edges that are not hidden.
Spot strip_spot(float u, float v, vec2 metres, vec3 p, bool below, bool above, bool sides)
{
    float edge = 1;
    if (below) edge = std::min(edge, v * metres.y);
    if (above) edge = std::min(edge, (1 - v) * metres.y);
    if (sides) edge = std::min({edge, u * metres.x, (1 - u) * metres.x});
    Spot s = anywhere_on_it(p, hem(edge, 0.013f) + 1.0f * sharp(noise3(vec3(u * metres.x * 14, v * metres.y * 30, 3), 71)));
    s.tone *= 1.05f - 0.22f * smooth(0.006f, 0.0f, edge);
    return s;
}

}   // namespace

// book-begin: coat-pictures
void raincoat_pictures()
{
    std::vector<uint8_t> tone(kWide * kHigh * 4, 128), relief = tone, orm = tone;
    // `place(u, v)`: the point on the coat; the slope of the relief is measured
    // in the millimetres that a pixel covers there.
    const auto paint = [&](const Patch& patch, const std::function<vec3(float, float)>& place, const std::function<Spot(float, float, vec3)>& spot) {
        std::vector<vec3> points(static_cast<size_t>(patch.w) * patch.h);
        std::vector<Spot> spots(points.size());
        const auto at = [&](int x, int y) { return static_cast<size_t>(std::clamp(y, 0, patch.h - 1)) * patch.w + static_cast<size_t>(std::clamp(x, 0, patch.w - 1)); };
        for (int y = 0; y < patch.h; ++y) {
            for (int x = 0; x < patch.w; ++x) {
                const float u = (static_cast<float>(x) + 0.5f - 4) / static_cast<float>(patch.w - 8), v = 1 - (static_cast<float>(y) + 0.5f - 4) / static_cast<float>(patch.h - 8);
                points[at(x, y)] = place(u, v);
                spots[at(x, y)] = spot(u, v, points[at(x, y)]);
            }
        }
        for (int y = 0; y < patch.h; ++y) {
            for (int x = 0; x < patch.w; ++x) {
                const auto slope = [&](size_t a, size_t b) { return (spots[b].relief - spots[a].relief) / std::max(1000 * glm::length(points[b] - points[a]), 1.0f); };
                const vec3 n = glm::normalize(vec3(-slope(at(x - 1, y), at(x + 1, y)), -slope(at(x, y + 1), at(x, y - 1)), 1));
                const Spot& s = spots[at(x, y)];
                const size_t to = (static_cast<size_t>(patch.y + y) * kWide + static_cast<size_t>(patch.x + x)) * 4;
                for (int k = 0; k < 3; ++k) {
                    tone[to + static_cast<size_t>(k)] = byte(to_srgb(saturate(kCoatTone * s.tone[k])));
                    relief[to + static_cast<size_t>(k)] = byte(n[k] * 0.5f + 0.5f);
                }
                orm[to] = 255, orm[to + 1] = byte(std::clamp(s.roughness, 0.25f, 0.50f)), orm[to + 2] = 0;
            }
        }
    };
    // How far out the body is, in a coarse table: the formula is slow.
    constexpr int across = 128, up = 96;
    std::vector<float> reach(static_cast<size_t>(across + 1) * (up + 1));
    for (int j = 0; j <= up; ++j) {
        for (int i = 0; i <= across; ++i) {
            const float angle = u_to_around(static_cast<float>(i) / across), y = glm::mix(kLowest, kTop, static_cast<float>(j) / up);
            float r = 0.36f;
            while (r > 0.03f && body({r * std::sin(angle), std::max(y, kHem + 0.001f), r * std::cos(angle)}) > 0) r -= 0.002f;
            reach[static_cast<size_t>(j) * (across + 1) + static_cast<size_t>(i)] = r;
        }
    }
    paint(kBody, [&](float u, float v) {
        const float x = std::clamp(u, 0.0f, 0.9999f) * across, y = std::clamp(v, 0.0f, 0.9999f) * up;
        const size_t i = static_cast<size_t>(x), j = static_cast<size_t>(y);
        const auto r = [&](size_t a, size_t b) { return reach[b * (across + 1) + a]; };
        const float fx = x - static_cast<float>(i), fy = y - static_cast<float>(j), out = glm::mix(glm::mix(r(i, j), r(i + 1, j), fx), glm::mix(r(i, j + 1), r(i + 1, j + 1), fx), fy), angle = u_to_around(u);
        return vec3(out * std::sin(angle), glm::mix(kLowest, kTop, v), out * std::cos(angle));
    }, [&](float u, float, vec3 p) {
        const float angle = u_to_around(u);
        return body_spot(p, angle > kPi2 / 2 ? angle - kPi2 : angle < -kPi2 / 2 ? angle + kPi2 : angle);
    });
    for (int side = 0; side < 2; ++side) {
        const Sleeve& s = sleeve(side);
        const auto metres = [&](float u) { return u * (s.end + kBefore + 0.01f) - kBefore; };
        paint(kSleeves[side], [&](float u, float v) {
            const float m = std::clamp(metres(u), s.metres.front(), s.end - 1e-4f), angle = u_to_around(v);
            size_t i = 0;
            while (i + 2 < s.metres.size() && s.metres[i + 1] <= m) ++i;
            const vec3 along = glm::normalize(s.middle[i + 1] - s.middle[i]), middle = glm::mix(s.middle[i], s.middle[i + 1], (m - s.metres[i]) / (s.metres[i + 1] - s.metres[i])) + along * (metres(u) - m);
            return middle + std::sqrt(std::max(1 - std::pow(std::min(metres(u), 0.0f) / 0.080f, 2.0f), 0.05f)) * sleeve_radius(side, m) * (std::cos(angle) * glm::cross(s.across, along) + std::sin(angle) * s.across);
        }, [&](float u, float v, vec3 p) {
            const float angle = u_to_around(v);
            return sleeve_spot(side, metres(u), angle > kPi2 / 2 ? angle - kPi2 : angle < -kPi2 / 2 ? angle + kPi2 : angle, p);
        });
    }
    const auto strip = [&](const Patch& patch, vec2 metres, vec3 low, bool below, bool above, bool sides) {
        paint(patch, [=](float u, float v) { return low + vec3(u * metres.x, v * metres.y, 0); }, [=](float u, float v, vec3 p) { return strip_spot(u, v, metres, p, below, above, sides); });
    };
    strip(kFlap, {0.31f, 0.17f}, {-0.155f, 1.215f, 0.14f}, true, false, false);
    strip(kBelt, {0.25f, 0.05f}, {-0.125f, 0.985f, 0.14f}, true, true, true);
    strip(kCollar, {0.55f, 0.06f}, {-0.27f, 1.41f, 0.10f}, true, false, true);
    strip(kSlit, {0.05f, 0.46f}, {0, kHem + 0.012f, 0.24f}, true, false, true);
    strip(kPocketFlap, {0.17f, 0.062f}, {0.20f, 0.88f, 0.05f}, true, false, true);
    save("coat_base.jpg", kWide, kHigh, tone, 88);
    save("coat_normal.jpg", kWide, kHigh, relief, 92);
    save("coat_orm.jpg", kWide, kHigh, orm, 88);
}
// book-end: coat-pictures

float coat_back(float x, float y)
{
    return first_cloth([&](float z) { return vec3(x, y, z); }, 0.32f, 0);
}

MeshData raincoat()
{
    MeshData grown_cloth = grown(coat, {-0.42f, 0.33f, -0.42f}, {0.42f, 1.78f, 0.42f}, 0.0262f), cloth = grown_cloth;
    cloth.indices.clear();
    for (size_t i = 0; i < grown_cloth.indices.size(); i += 3) {   // no lid below
        const auto p = [&](size_t k) { return grown_cloth.vertices[grown_cloth.indices[i + k]].position; };
        if (glm::normalize(glm::cross(p(1) - p(0), p(2) - p(0))).y < -0.6f && p(0).y < kHem + 0.02f) continue;
        for (size_t k = 0; k < 3; ++k) cloth.indices.push_back(grown_cloth.indices[i + k]);
    }
    place_in_pictures(cloth);

    // Sewn on: `above` says how far a strip stands off, for u, v in 0..1. Where it is less than 0 it is hidden.
    const auto sewn_on = [&](const Patch& patch, int across, int up, const std::function<vec3(float, float)>& place) {
        append(cloth, sheet(across, up, place, [&](float u, float v) { return patch.at(u, v); }));
    };
    const auto behind = [](vec2 low, vec2 high, const std::function<float(float, float)>& above) {
        return [=](float u, float v) {
            const float x = glm::mix(low.x, high.x, u), y = glm::mix(low.y, high.y, v);
            return vec3(x, y, coat_back(x, y) + above(u, v));
        };
    };
    const auto rim = [](float x, float wide) { return smooth(0, wide, std::min(x, 1 - x)); };
    // A slit, a flap over the shoulders, loose below, and half a belt.
    sewn_on(kSlit, 4, 18, behind({0.000f, kHem + 0.012f}, {0.050f, 0.84f}, [](float u, float v) { return 0.014f * u * smooth(1, 0.9f, v) * smooth(1.0f, 0.93f, u) - 0.002f; }));
    sewn_on(kFlap, 14, 6, behind({-0.155f, 1.215f}, {0.155f, 1.385f}, [=](float u, float v) { return glm::mix(0.013f, -0.003f, v) * rim(u, 0.12f) - 0.002f; }));
    sewn_on(kBelt, 10, 4, behind({-0.125f, 0.985f}, {0.125f, 1.035f}, [=](float u, float v) { return 0.011f * rim(v, 0.2f) * rim(u, 0.06f) - 0.002f; }));
    // A collar around the neck, lying on the shoulders, and a flap over the right pocket.
    sewn_on(kCollar, 28, 3, [&](float u, float v) {
        const float angle = glm::mix(-2.45f, 2.45f, u), out = glm::mix(0.158f, 0.098f, v);
        const float y = first_cloth([&](float t) { return vec3(out * std::sin(angle), t, out * std::cos(angle)); }, 1.480f, 1.30f);
        return vec3(out * std::sin(angle), y + 0.008f * smooth(1.0f, 0.45f, v) * smooth(0.0f, 0.10f, v + 0.05f) * rim(u, 0.22f) - 0.002f, out * std::cos(angle));
    });
    sewn_on(kPocketFlap, 7, 3, [&](float u, float v) {
        const float angle = glm::mix(1.02f, 1.86f, u), y = glm::mix(0.875f, 0.937f, v) - 0.012f * u;
        const vec3 out(std::sin(angle), 0, std::cos(angle));
        const float r = first_cloth([&](float t) { return vec3(0, y, 0) + out * t; }, 0.36f, 0.05f);
        return vec3(0, y, 0) + out * (r + glm::mix(0.011f, 0.000f, v) * rim(u, 0.08f) - 0.002f);
    });
    return cloth;
}

Hold hold_coat(vec3 p)
{
    std::array<float, kBones> w{};
    const auto share = [&](Bone a, Bone b, float t, float all) { w[a] += all * (1 - t), w[b] += all * t; };
    // Arms first: how much nearer to the sleeve than to the rest.
    float left = 1;
    for (int side = 0; side < 2; ++side) {
        const Bone arm = side ? RightArm : LeftArm, hand = side ? RightHand : LeftHand;
        const vec3 a = kRest[arm].at, b = kRest[hand].at, c = side ? kGrip : kPocket;
        const float upper = capsule(p, a, b, 0.066f, 0.060f), lower = capsule(p, b, c, 0.060f, 0.055f), body = std::min(egg(p, {0, 1.225f, 0.005f}, {0.190f, 0.225f, 0.132f}), (glm::length(vec2(p.x, p.z) / coat_size(p.y)) - 1) * 0.15f + (p.y > 1.2f ? 1.0f : 0.0f));
        float mine = smooth(-0.030f, 0.030f, body - std::min(upper, lower));
        if (upper < lower) mine *= smooth(-0.02f, 0.09f, glm::dot(p - a, glm::normalize(b - a)));   // the shoulder belongs to both
        if (!side) mine *= smooth(0.0f, 0.10f, glm::length(p - c) - 0.02f);                           // the pocket to the coat
        const float bend = smooth(-0.05f, 0.05f, glm::dot(p - b, glm::normalize(glm::normalize(b - a) + glm::normalize(c - b))));
        share(arm, hand, bend, mine * left);
        left *= 1 - mine;
    }
    if (p.y < 0.90f) {
        const float loose = loose_coat(p.y) * left;
        w[Hips] += left - loose;
        const vec2 d = glm::normalize(vec2(p.x, p.z) / coat_size(p.y) + 1e-6f);
        for (int c = 0; c < 4; ++c) {
            const float here = loose * corner_share(c, d), low = lower_coat(p.y);
            w[static_cast<size_t>(CoatFrontLeft + c)] += here * (1 - low);
            w[static_cast<size_t>(HemFrontLeft + c)] += here * low;
        }
    } else if (p.y < 1.115f) {
        share(Hips, Spine, smooth(0.92f, 1.08f, p.y), left);
    } else if (p.y < 1.35f) {
        share(Spine, Chest, smooth(1.12f, 1.28f, p.y), left);
    } else {
        share(Chest, Head, smooth(1.44f, 1.54f, p.y), left);
    }
    Hold h;
    float sum = 0;
    for (int k = 0; k < 4; ++k) {   // the four strongest
        const auto best = std::max_element(w.begin(), w.end());
        h.joints[k] = static_cast<int>(best - w.begin()), h.weights[k] = *best, sum += *best;
        *best = 0;
    }
    h.weights /= sum;
    return h;
}

}   // namespace alley
