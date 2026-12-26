// What one sees who looks down: pictures of the track, of the soil under the grass, of fields, and of the faces of stones. Colours are those of dry and damp loam, humus, straw and
// limestone (docs/superpowers/research/plants.md, "At one's feet"). What is larger than two centimetres is not painted but stands there (track.cpp).
#include "canvas.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>

namespace land {

namespace {

constexpr vec3 kDry(0.265f, 0.193f, 0.125f), kLoam(0.190f, 0.132f, 0.082f), kDamp(0.120f, 0.081f, 0.049f), kHumus(0.076f, 0.053f, 0.034f), kStraw(0.36f, 0.290f, 0.155f), kOldStraw(0.200f, 0.163f, 0.105f),
    kMoss(0.070f, 0.100f, 0.024f);

float normal_chance(Rng& rng) { return rng.unit() + rng.unit() + rng.unit() + rng.unit() - 2.0f; }        // about -2 to 2, mostly near 0
vec3 stone_color(Rng& rng)
{
    static constexpr vec3 kinds[] = {{0.33f, 0.295f, 0.232f}, {0.27f, 0.240f, 0.192f}, {0.23f, 0.215f, 0.19f}, {0.18f, 0.172f, 0.158f}, {0.27f, 0.205f, 0.14f}, {0.24f, 0.150f, 0.105f}, {0.125f, 0.12f, 0.115f}, {0.44f, 0.42f, 0.38f}};
    const float u = rng.unit();
    return kinds[u < 0.24f ? 0 : u < 0.48f ? 1 : u < 0.62f ? 2 : u < 0.72f ? 3 : u < 0.84f ? 4 : u < 0.90f ? 5 : u < 0.96f ? 6 : 7] * rng.in(0.78f, 1.12f);
}

}   // namespace

// A section of the track, seen from above: 3.2 metres from edge to edge and 6.4 along it. Wheels have made its ruts smooth and pale; what they throw out lies beside them; the middle and the edges are
// soil with grass in it, and the very edge is the same as the ground of the meadow, so that nobody sees where the one ends.
void track_floor()
{
    constexpr float kWide = kTrackWide, kLong = kTrackRepeats;
    const auto rut_at = [](vec2 p) {
        const float v = p.y / kLong, side = std::abs(p.x - kWide / 2) + 0.05f * noise2({v * 9, p.x > kWide / 2 ? 2.5f : 7.5f}, 9, 0, 151) + 0.025f * noise2({v * 31, p.x > kWide / 2 ? 2.5f : 7.5f}, 31, 0, 152);
        return ramp(0.40f, 0.20f, std::abs(side - kRut));
    };
    const auto edge_at = [](vec2 p) {
        const vec2 uv = p / vec2(kWide, kLong);
        return ramp(1.02f, 1.36f, std::abs(p.x - kWide / 2) + 0.26f * noise2(uv * vec2(7, 14), 7, 14, 153) + 0.12f * noise2(uv * vec2(23, 46), 23, 46, 154));
    };
    const Strewn small_crumbs(760, 1520, 164), large_crumbs(250, 500, 167), plates(42, 84, 162);
    Canvas c(2048, 4096, kWide, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / vec2(kWide, kLong);
        const float rut = rut_at(p), edge = edge_at(p), middle = ramp(0.55f, 0.20f, std::abs(p.x - kWide / 2) + 0.10f * noise2(uv * vec2(11, 22), 11, 22, 150));
        const float broad = fbm2(uv * vec2(6, 12), 6, 12, 5, 155), fine = noise2(uv * vec2(1400, 2800), 1400, 2800, 156), patchy = fbm2(uv * vec2(34, 68), 34, 68, 4, 157);
        // Loose soil: crumbs of 4 and 11 millimetres. In the ruts wheels have ground them to dust and pressed them flat.
        const float small = small_crumbs.grains(uv), large = large_crumbs.grains(uv), loose = saturate(1 - 0.80f * rut + 0.8f * patchy) * saturate(0.75f + 1.6f * patchy);
        vec3 color = glm::mix(kLoam, kDry, saturate(0.35f + 1.5f * broad + 0.40f * rut + 1.0f * patchy));
        color = glm::mix(color, kHumus * 1.5f, saturate(0.75f * middle + 0.9f * middle * patchy));
        color = glm::mix(color, kHumus, 0.94f * edge);
        color *= (1 + 0.16f * fine) * (1 + loose * (0.55f * small + 0.45f * large - 0.52f));
        float high = 0.0045f * patchy * (1 - 0.7f * rut) + 0.005f * broad + 0.0005f * fine + loose * (0.0022f * small + 0.0052f * large);
        // Rain washes the ruts out: it leaves pale sand in long tongues, and in the hollows fine mud that stays dark for days.
        const float sand = rut * ramp(0.05f, 0.42f, noise2(uv * vec2(24, 11), 24, 11, 168) + 0.45f * noise2(uv * vec2(70, 40), 70, 40, 169)), low = noise2(uv * vec2(4, 7), 4, 7, 158) + 0.35f * noise2(uv * vec2(15, 31), 15, 31, 159);
        color = glm::mix(color, vec3(0.335f, 0.268f, 0.182f) * (1 + 0.28f * fine), 0.62f * sand);
        high += 0.0016f * sand;
        const float damp = ramp(0.55f, 0.95f, 0.5f * rut + 0.62f * low + 0.45f * patchy + 0.25f);
        color *= glm::mix(vec3(1), vec3(0.56f, 0.52f, 0.48f), damp * (1 - 0.7f * edge));
        // Where water has stood the mud has dried and burst. A crack is widest where three meet, thins out on its way to the next such place, and not every one gets there; the plates curl up along it.
        const float stood = rut * ramp(0.20f, 0.40f, low);
        if (stood > 0.02f) {
            const Strewn::Nearest cell = plates.nearest(uv + 0.17f * vec2(noise2(uv * vec2(90, 180), 90, 180, 160), noise2(uv * vec2(90, 180), 90, 180, 161)) / vec2(plates.across, plates.down));
            const float apart = cell.second - cell.first, meets = ramp(0.42f, 0.0f, cell.third - cell.first), edge_number = cell.number + cell.other, strong = saturate(1.7f * (edge_number * 7.31f - std::floor(edge_number * 7.31f)) - 0.35f);
            const float opens = (0.012f + 0.085f * meets * meets) * (0.25f + 0.75f * std::max(strong, meets)) * (strong > 0 || meets > 0.55f ? 1.0f : 0.0f), gap = opens > 0 ? ramp(opens, 0.35f * opens, apart) : 0.0f;
            const float curls = opens > 0 ? ramp(0.30f, 0.04f, apart) * std::max(strong, 0.6f * meets) : 0.0f;
            color = glm::mix(color, glm::mix(kLoam, kDry, 0.30f + 0.45f * cell.number) * (1 + 0.10f * fine + 0.45f * patchy + 0.07f * curls), 0.70f * stood);
            color = glm::mix(color, kDamp * 0.85f, stood * gap * saturate(0.35f + 16 * opens));
            high += stood * (0.0030f * curls * (1 - gap) - 0.0050f * gap * saturate(12 * opens));
        }
        return {high, color};
    });
    Rng rng(61);
    const auto anywhere = [&] { return vec2(rng.unit() * kWide, rng.unit() * kLong); };
    for (int i = 0; i < 1500; ++i) {        // crumbs of soil, beside the ruts
        const vec2 at = anywhere();
        if (rng.unit() < 0.85f * rut_at(at)) continue;
        c.clod(at, 0.005f + 0.016f * rng.unit() * rng.unit(), 0.42f, glm::mix(kLoam, kHumus * 1.2f, edge_at(at)) * rng.in(0.85f, 1.2f), rng);
    }
    for (int i = 0; i < 110000; ++i) {
        const vec2 at = anywhere();
        const float rut = rut_at(at), edge = edge_at(at), beside = 4 * rut * (1 - rut), heaps = 0.55f + 1.3f * noise2(at / vec2(kWide, kLong) * vec2(13, 26), 13, 26, 163);
        if (rng.unit() > heaps * (0.30f + 0.70f * beside) * (1 - 0.80f * edge) * (1 - 0.35f * rut)) continue;
        const float size = std::clamp(0.0074f * std::exp(0.62f * normal_chance(rng)), 0.0030f, 0.019f);
        c.stone(at, size, rut > 0.6f ? rng.in(0.10f, 0.22f) : rng.in(0.28f, 0.55f), rut > 0.6f ? 0.34f : 0.12f, rng.unit() < 0.3f, stone_color(rng), rng);
    }
    for (int i = 0; i < 9000; ++i) {
        const vec2 at = anywhere();
        const float edge = edge_at(at), rut = rut_at(at);
        if (rng.unit() > 0.05f + 0.9f * edge + 0.08f * (1 - rut)) continue;
        const float grey = rng.unit(), light = rng.in(0.7f, 1.1f);
        c.straw(at, rng.in(0, 2 * kPi), rng.in(0.012f, 0.085f), rng.in(0.0016f, 0.0034f), light * glm::mix(kOldStraw, kStraw, grey * grey), light * glm::mix(kOldStraw, kStraw, grey), rng);
    }
    for (int i = 0; i < 16000; ++i) {       // low grass, where no wheel goes
        const vec2 at = anywhere();
        const float edge = edge_at(at), middle = ramp(0.50f, 0.20f, std::abs(at.x - kWide / 2)), patch = noise2(at / vec2(kWide, kLong) * vec2(8, 16), 8, 16, 165) + 0.5f * noise2(at / vec2(kWide, kLong) * vec2(21, 42), 21, 42, 166);
        if (rng.unit() > std::max(middle * ramp(-0.35f, 0.25f, patch), 0.8f * edge)) continue;
        const vec3 of = rng.in(0.75f, 1.15f) * glm::mix(vec3(0.060f, 0.120f, 0.026f), vec3(0.135f, 0.165f, 0.050f), rng.unit());
        c.straw(at, rng.in(0, 2 * kPi), rng.in(0.015f, 0.055f), rng.in(0.0018f, 0.0034f), of, of * 1.15f, rng);
    }
    for (int i = 0; i < 340; ++i) c.leaf(anywhere(), rng.in(0, 2 * kPi), rng.in(0.008f, 0.022f), rng.in(0.005f, 0.012f), vec3(0.150f, 0.098f, 0.055f) * rng.in(0.7f, 1.3f), rng);
    c.write("land_track", 0.55f);
}

// The floor of the meadow, two metres of it: humus in crumbs, moss, dead blades of last year and this, and small plants pressed to the ground.
void soil_floor()
{
    constexpr float kWide = 2;
    constexpr int kSize = 2048;
    const Strewn small_crumbs(470, 470, 177), large_crumbs(150, 150, 180);
    Canvas c(kSize, kSize, kWide, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / kWide;
        const float broad = fbm2(uv * 5.0f, 5, 5, 4, 171), crumb = fbm2(uv * 45.0f, 45, 45, 4, 172), moss = ramp(0.04f, 0.20f, noise2(uv * 6.0f, 6, 6, 173) + 0.45f * noise2(uv * 19.0f, 19, 19, 174));
        const float tufts = 0.55f * small_crumbs.grains(uv) + 0.5f * std::abs(noise2(uv * 330.0f, 330, 330, 176));
        const float small = small_crumbs.grains(uv), large = large_crumbs.grains(uv);
        const vec3 earth = glm::mix(kHumus * 0.85f, kLoam * 0.72f, saturate(0.35f + 1.1f * broad + 0.8f * crumb)) * (0.45f + 0.55f * small + 0.55f * large);
        return {0.006f * crumb + 0.006f * broad + (1 - moss) * (0.0025f * small + 0.0060f * large) + moss * (0.007f + 0.004f * tufts), glm::mix(earth, kMoss * (0.75f + 1.1f * tufts), 0.88f * moss)};
    });
    Rng rng(62);
    const auto anywhere = [&] { return kWide * vec2(rng.unit(), rng.unit()); };
    for (int i = 0; i < 1600; ++i) c.clod(anywhere(), 0.004f + 0.014f * rng.unit() * rng.unit(), 0.45f, kHumus * rng.in(0.9f, 1.7f), rng);
    for (int i = 0; i < 160; ++i) c.stone(anywhere(), rng.in(0.004f, 0.014f), 0.3f, 0.35f, rng.unit() < 0.5f, stone_color(rng) * 0.8f, rng);
    for (int i = 0; i < 5200; ++i) {        // the oldest lie below
        const float fresh = static_cast<float>(i) / 5200 * rng.in(0.4f, 1), light = rng.in(0.55f, 1.0f);
        const vec3 of = light * glm::mix(kOldStraw * 0.8f, kStraw, fresh * fresh);
        c.straw(anywhere(), rng.in(0, 2 * kPi), rng.in(0.03f, 0.16f), rng.in(0.0018f, 0.0044f), of, of * rng.in(0.8f, 1.25f), rng);
    }
    for (int i = 0; i < 900; ++i) {         // blades that are pressed down but still green
        const vec3 of = glm::mix(vec3(0.062f, 0.125f, 0.026f), vec3(0.12f, 0.17f, 0.045f), rng.unit());
        c.straw(anywhere(), rng.in(0, 2 * kPi), rng.in(0.04f, 0.14f), rng.in(0.0022f, 0.0045f), of, of * 1.2f, rng);
    }
    for (int i = 0; i < 260; ++i) c.leaf(anywhere(), rng.in(0, 2 * kPi), rng.in(0.012f, 0.034f), rng.in(0.008f, 0.018f), vec3(0.135f, 0.088f, 0.050f) * rng.in(0.7f, 1.4f), rng);
    for (int i = 0; i < 20; ++i) {          // daisies, plantain and what else keeps low
        const vec2 at = anywhere();
        const float size = rng.in(0.025f, 0.060f), turned = rng.in(0, 7);
        const int leaves = 7 + static_cast<int>(rng.next() % 5);
        const vec3 of = glm::mix(vec3(0.052f, 0.110f, 0.024f), vec3(0.085f, 0.145f, 0.035f), rng.unit());
        for (int k = 0; k < leaves; ++k) c.leaf(at, turned + 2.4f * static_cast<float>(k), size * rng.in(0.7f, 1.1f), 0.42f * size, of * rng.in(0.85f, 1.15f), rng);
    }
    c.write("land_soil", 0.6f);
}

// Between the rows of a field: a crust that rain has beaten smooth, clods that have kept their shape, a few stones. Three metres.
void field_floor()
{
    constexpr float kWide = 3;
    constexpr int kSize = 1024;
    const Strewn small_crumbs(520, 520, 186), large_crumbs(150, 150, 189);
    Canvas c(kSize, kSize, kWide, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / kWide;
        const float broad = fbm2(uv * 6.0f, 6, 6, 4, 181), crumb = fbm2(uv * 60.0f, 60, 60, 4, 182);
        const float small = small_crumbs.grains(uv), large = large_crumbs.grains(uv);
        return {0.012f * broad + 0.006f * crumb + 0.0030f * small + 0.0080f * large, glm::mix(kDamp * 1.4f, kDry * 0.95f, saturate(0.45f + 1.0f * broad + 0.7f * crumb)) * (0.42f + 0.50f * small + 0.62f * large)};
    });
    Rng rng(63);
    const auto anywhere = [&] { return kWide * vec2(rng.unit(), rng.unit()); };
    for (int i = 0; i < 9000; ++i) c.clod(anywhere(), std::clamp(0.012f * std::exp(0.6f * normal_chance(rng)), 0.005f, 0.045f), rng.in(0.25f, 0.5f), glm::mix(kLoam, kDry, rng.unit()) * rng.in(0.8f, 1.1f), rng);
    for (int i = 0; i < 700; ++i) c.stone(anywhere(), std::clamp(0.010f * std::exp(0.5f * normal_chance(rng)), 0.004f, 0.030f), rng.in(0.2f, 0.45f), 0.3f, rng.unit() < 0.4f, stone_color(rng), rng);
    for (int i = 0; i < 500; ++i) c.straw(anywhere(), rng.in(0, 2 * kPi), rng.in(0.02f, 0.09f), rng.in(0.002f, 0.004f), kOldStraw * rng.in(0.7f, 1.2f), kOldStraw, rng);
    c.write("land_field", 0.55f);
}

// A meadow that has been cut: stubs seen from above, clippings that were left, and soil between them. Two metres.
void cut_floor()
{
    constexpr float kWide = 2;
    constexpr int kSize = 1024;
    const Strewn crumbs(160, 160, 198);
    Canvas c(kSize, kSize, kWide, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / kWide;
        const float broad = fbm2(uv * 5.0f, 5, 5, 4, 184), crumb = fbm2(uv * 50.0f, 50, 50, 4, 185);
        const float large = crumbs.grains(uv);
        return {0.006f * crumb + 0.006f * broad + 0.005f * large, (0.55f + 0.65f * large) * glm::mix(kHumus, vec3(0.085f, 0.115f, 0.035f), saturate(0.55f + 1.3f * broad + 0.8f * crumb))};
    });
    Rng rng(64);
    const auto anywhere = [&] { return kWide * vec2(rng.unit(), rng.unit()); };
    for (int i = 0; i < 9500; ++i) {
        const float u = rng.unit(), light = rng.in(0.7f, 1.1f);
        const vec3 of = light * (u < 0.45f ? glm::mix(kOldStraw, kStraw, rng.unit()) : glm::mix(vec3(0.090f, 0.150f, 0.036f), vec3(0.205f, 0.225f, 0.085f), rng.unit()));
        c.straw(anywhere(), rng.in(0, 2 * kPi), u < 0.3f ? rng.in(0.05f, 0.14f) : rng.in(0.012f, 0.05f), rng.in(0.002f, 0.0045f), of, of * rng.in(0.85f, 1.3f), rng);
    }
    c.write("land_cut", 0.55f);
}

// Gravel that cars have pressed into the ground, with dust between its stones and a little of what the wind has brought. Three metres.
void gravel_floor()
{
    constexpr float kWide = 3;
    constexpr int kSize = 2048;
    const Strewn grit(620, 620, 240), crumbs(210, 210, 241);
    Canvas c(kSize, kSize, kWide, [&](vec2 p) -> std::pair<float, vec3> {
        const vec2 uv = p / kWide;
        const float broad = fbm2(uv * 4.0f, 4, 4, 4, 242), fine = fbm2(uv * 50.0f, 50, 50, 4, 243), small = grit.grains(uv), large = crumbs.grains(uv);
        const vec3 dust = glm::mix(vec3(0.150f, 0.136f, 0.115f), vec3(0.225f, 0.205f, 0.172f), saturate(0.5f + 1.1f * broad + 0.6f * fine));
        return {0.008f * broad + 0.003f * fine + 0.0028f * small + 0.0050f * large, dust * (0.50f + 0.45f * small + 0.45f * large)};
    });
    Rng rng(66);
    const auto anywhere = [&] { return kWide * vec2(rng.unit(), rng.unit()); };
    for (int i = 0; i < 17000; ++i) c.stone(anywhere(), std::clamp(0.011f * std::exp(0.45f * normal_chance(rng)), 0.005f, 0.038f), rng.in(0.25f, 0.55f), rng.in(0.15f, 0.5f), rng.unit() < 0.3f, glm::mix(stone_color(rng), vec3(0.24f, 0.235f, 0.225f), 0.45f), rng);
    for (int i = 0; i < 260; ++i) c.straw(anywhere(), rng.in(0, 2 * kPi), rng.in(0.02f, 0.08f), rng.in(0.0015f, 0.003f), kOldStraw * rng.in(0.7f, 1.1f), kOldStraw, rng);
    for (int i = 0; i < 60; ++i) c.leaf(anywhere(), rng.in(0, 2 * kPi), rng.in(0.015f, 0.035f), rng.in(0.008f, 0.018f), vec3(0.135f, 0.095f, 0.055f) * rng.in(0.7f, 1.3f), rng);
    c.write("land_gravel", 0.55f);
}

// Faces of stones, four by four, for all that lie on the track: limestone most of them, granite, sandstone, slate, a piece of quartz. Soil sticks to each.
void pebble_faces()
{
    constexpr int kSize = 1024;
    const auto face = [](float u, float v) { return std::min(static_cast<int>(v * 4), 3) * 4 + std::min(static_cast<int>(u * 4), 3); };
    const Field height(kSize, kSize, [&](float u, float v) {
        const int f = face(u, v);
        const vec2 at = vec2(u, v) * 4.0f + 17.0f * static_cast<float>(f);
        const float layers = f % 5 == 3 ? noise2({at.x * 2 + noise2(at * 3.0f, 0, 0, 195), at.y * 17}, 0, 0, 191) : 0.0f;
        return 0.0045f * fbm2(at * 5.0f, 0, 0, 5, 190) + 0.0015f * layers - 0.0022f * ramp(0.35f, 0.6f, noise2(at * 13.0f, 0, 0, 192));
    });
    static constexpr vec3 kinds[16] = {{0.36f, 0.33f, 0.27f}, {0.30f, 0.275f, 0.23f}, {0.25f, 0.235f, 0.21f}, {0.27f, 0.205f, 0.14f}, {0.33f, 0.295f, 0.235f}, {0.21f, 0.205f, 0.195f}, {0.29f, 0.27f, 0.235f}, {0.18f, 0.175f, 0.17f},
                                       {0.23f, 0.145f, 0.100f}, {0.38f, 0.35f, 0.30f}, {0.26f, 0.235f, 0.19f}, {0.115f, 0.112f, 0.110f}, {0.31f, 0.28f, 0.22f}, {0.44f, 0.42f, 0.38f}, {0.24f, 0.19f, 0.135f}, {0.28f, 0.265f, 0.24f}};
    save_color("land_pebbles.jpg", kSize, kSize, [&](int x, int y) {
        const float u = (static_cast<float>(x) + 0.5f) / kSize, v = (static_cast<float>(y) + 0.5f) / kSize, h = height.at(x, y);
        const int f = face(u, v);
        const vec2 at = vec2(u, v) * 4.0f + 17.0f * static_cast<float>(f);
        vec3 c = kinds[f] * (1 + 0.30f * fbm2(at * 4.0f, 0, 0, 4, 193) + 45.0f * h);
        if (f % 4 == 1) c *= 1 + 0.55f * noise2(at * 34.0f, 0, 0, 194);              // grains of granite
        if (f % 4 == 2) c = glm::mix(c, vec3(0.46f, 0.44f, 0.40f), 0.6f * ramp(0.05f, 0.02f, std::abs(noise2(at * 2.2f, 0, 0, 196))));       // a vein
        return glm::mix(c, kLoam, 0.62f * ramp(-0.05f, 0.35f, fbm2(at * 3.0f, 0, 0, 5, 197)));
    }, 92);
    save_normal("land_pebbles_n.jpg", height, 0.25f / kSize, 93);
}

}   // namespace land
