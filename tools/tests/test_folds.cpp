// Folds in the shape of clothes (people/relief.h, people/folds.h), on cloth that is made here: reliefs of hills whose heights are known, a sleeve with a seam, and
// a skirt below a jacket. Mistakes 636 to 640.
#include "../paint.h"
#include "../people/folds.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>

using glm::mat4, glm::vec2, glm::vec3;

static int g_failures = 0;
static uint32_t g_break = 0;
static void expect(bool right, const std::string& what)
{
    std::printf("%s %s\n", right ? "  ok" : "FAIL", what.c_str());
    g_failures += !right;
}
static std::string mm(float metres) { return std::to_string(static_cast<int>(std::lround(metres * 10000))) + " tenths of a millimetre"; }

constexpr uint32_t kSide = 256;
constexpr float kPixel = 0.002f;            // metres
constexpr float kWhole = kPixel * kSide;    // the width of the whole picture

// Folds as those of trousers: 4 to 8 cm from one to the next, up to 5 mm high. Of pixels, x to the right and y down.
static float hill(vec2 pixel)
{
    const vec2 p = pixel * kPixel;
    return 0.0025f * std::sin(p.x * 80 + 1.3f * std::sin(p.y * 40)) + 0.0020f * std::sin(p.y * 110 + p.x * 50) + 0.0008f * std::sin((p.x - p.y) * 110);
}
// A seam: a thin ridge, drawn by somebody who had up where it belongs.
static float seam(vec2 pixel) { return 0.0006f * std::exp(-0.5f * std::pow((pixel.y - 0.12f * pixel.x - 100) / 1.2f, 2.0f)); }

static std::vector<uint8_t> relief_of(float (*height)(vec2), float (*fine)(vec2), float up)
{
    std::vector<uint8_t> out;
    for (uint32_t y = 0; y < kSide; ++y) for (uint32_t x = 0; x < kSide; ++x) {
        const vec2 at(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
        const auto slope = [&](float (*h)(vec2), vec2 d) { return (h(at + 0.5f * d) - h(at - 0.5f * d)) / kPixel; };
        const float right = slope(height, {1, 0}) + slope(fine, {1, 0}), rises = up * slope(height, {0, -1}) + slope(fine, {0, -1});
        const vec3 n = glm::normalize(vec3(-right, -rises, 1));
        for (int k = 0; k < 3; ++k) out.push_back(byte(n[k] * 0.5f + 0.5f));
        out.push_back(255);
    }
    return out;
}
static float flat(vec2) { return 0; }

// A square of cloth `side` wide whose picture lies between two places.
static void add_square(MeshData& mesh, vec2 low, vec2 high, int n)
{
    const uint32_t first = static_cast<uint32_t>(mesh.vertices.size());
    const uint32_t across = static_cast<uint32_t>(n) + 1;
    for (uint32_t y = 0; y < across; ++y) for (uint32_t x = 0; x < across; ++x) {
        const vec2 uv = low + (high - low) * vec2(x, y) / static_cast<float>(n);
        mesh.vertices.push_back({{uv.x * kWhole, -uv.y * kWhole, 0}, {0, 0, 1}, uv});
    }
    for (uint32_t y = 0; y + 1 < across; ++y) for (uint32_t x = 0; x + 1 < across; ++x) {
        const uint32_t a = first + y * across + x;
        for (const uint32_t i : {a, a + across, a + 1, a + 1, a + across, a + across + 1}) mesh.indices.push_back(i);
    }
}

static void check_relief()
{
    MeshData two;
    add_square(two, {0.02f, 0.02f}, {0.48f, 0.98f}, 4), add_square(two, {0.52f, 0.02f}, {0.98f, 0.98f}, 4);
    const Pattern p = pattern_of(two, kSide);
    expect(p.pieces == 2 && std::abs(p.metre - kPixel) < 1e-5f, "two pieces, and a pixel is 2 mm of cloth");

    const std::vector<uint8_t> right = relief_of(hill, seam, 1), wrong = relief_of(hill, seam, -1), none = relief_of(flat, flat, 1);
    std::vector<uint8_t> mixed = right;      // the left piece is upside down
    for (size_t i = 0; i < p.of_pixel.size(); ++i) if (p.of_pixel[i] == 1) std::copy_n(&wrong[4 * i], 4, &mixed[4 * i]);
    const std::vector<float> all_right = upright(p, right), one_wrong = upright(p, mixed), nothing = upright(p, none);
    expect(all_right[0] > 0.8f && all_right[1] > 0.8f, "hills are the slopes of something: " + std::to_string(all_right[0]) + ", " + std::to_string(all_right[1]));
    expect(one_wrong[0] < -0.8f && one_wrong[1] > 0.8f, "up and down exchanged in one of two: " + std::to_string(one_wrong[0]) + ", " + std::to_string(one_wrong[1]));
    expect(nothing[0] == 0 && nothing[1] == 0, "of flat cloth nobody can tell");

    std::vector<uint8_t> repaired = mixed;
    if (g_break != kBreakUpsideDown) put_upright(p, one_wrong, repaired);
    double before = 0, after = 0, count = 0;
    bool other_same = true;
    for (size_t i = 0; i < p.of_pixel.size(); ++i) {
        const auto off = [&](const std::vector<uint8_t>& r) { return std::abs(static_cast<double>(r[4 * i + 1]) - right[4 * i + 1]); };
        if (p.of_pixel[i] == 1) before += off(mixed), after += off(repaired), ++count;
        else for (size_t k = 0; k < 4; ++k) other_same &= repaired[4 * i + k] == mixed[4 * i + k];
    }
    expect(after < 0.25 * before, "put right: green is off by " + std::to_string(after / count) + " of 255, before by " + std::to_string(before / count));
    expect(other_same, "and the piece beside it is as it was, byte for byte");

    const std::vector<float> h = heights(p, repaired);
    double error[2] = {}, size[2] = {};
    for (uint32_t y = 20; y + 20 < kSide; ++y) for (uint32_t x = 0; x < kSide; ++x) {
        const size_t i = static_cast<size_t>(y) * kSide + x;
        const float to_middle = std::abs(static_cast<float>(x) - kSide * (p.of_pixel[i] == 1 ? 0.25f : 0.75f));
        if (!p.of_pixel[i] || to_middle > 40) continue;
        const double truth = static_cast<double>(hill(vec2(x, y) + 0.5f));
        error[p.of_pixel[i] - 1] += (h[i] - truth) * (h[i] - truth), size[p.of_pixel[i] - 1] += truth * truth;
    }
    for (int k = 0; k < 2; ++k) expect(error[k] < 0.09 * size[k], "heights of piece " + std::to_string(k + 1) + " are off by " + std::to_string(100 * std::sqrt(error[k] / size[k])) + " % of the folds");
    float rim = 0;
    for (const Vertex& v : two.vertices) {
        const glm::ivec2 at = glm::ivec2(v.uv * static_cast<float>(kSide));
        if (v.uv.x < 0.03f || v.uv.y < 0.03f) rim = std::max(rim, std::abs(h[static_cast<size_t>(at.y) * kSide + static_cast<size_t>(at.x)]));
    }
    expect(rim < 1e-5f, "at the rim of a piece nothing stands out");
}

// A tube of cloth around the y axis, sewn together at the back. Its upper half hangs on the joint `upper`, the rest on `lower`.
static BentPart tube(const char* name, float radius, float low, float high, int around, int rows, vec2 uv_low, vec2 uv_high, int upper, int lower)
{
    BentPart part{name, {}, {}};
    for (int y = 0; y <= rows; ++y) for (int x = 0; x <= around; ++x) {
        const vec2 f(static_cast<float>(x) / static_cast<float>(around), static_cast<float>(y) / static_cast<float>(rows));
        const float angle = 6.2831853f * f.x;
        const vec3 out(std::sin(angle), 0, std::cos(angle));
        part.mesh.vertices.push_back({radius * out + vec3(0, glm::mix(high, low, f.y), 0), out, glm::mix(uv_low, uv_high, f)});
        const float share = ramp(0.35f, 0.65f, f.y);
        part.holds.push_back({{upper, lower, 0, 0}, {1 - share, share, 0, 0}});
    }
    for (int y = 0; y < rows; ++y) for (int x = 0; x < around; ++x) {
        const uint32_t a = static_cast<uint32_t>(y * (around + 1) + x), b = a + static_cast<uint32_t>(around) + 1;
        for (const uint32_t i : {a, b, a + 1, a + 1, b, b + 1}) part.mesh.indices.push_back(i);
    }
    return part;
}
static vec3 moved_by(const Bends& pose, const Hold& hold, vec3 place)
{
    vec3 sum(0);
    for (int k = 0; k < 4; ++k) sum += hold.weights[k] * vec3(pose[static_cast<size_t>(hold.joints[k])] * glm::vec4(place, 1));
    return sum;
}

// Edges of a surface in a pose that have a triangle on one side only, but not at the two ends of the tube.
static size_t cracks(const BentPart& part, const Bends& pose, float low, float high)
{
    std::map<std::pair<std::tuple<int, int, int>, std::tuple<int, int, int>>, int> times;
    const auto key = [&](uint32_t i) {
        const vec3 p = moved_by(pose, part.holds[i], part.mesh.vertices[i].position) * 20000.0f;
        return std::tuple(static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y)), static_cast<int>(std::lround(p.z)));
    };
    size_t open = 0;
    for (int pass = 0; pass < 2; ++pass) for (size_t t = 0; t < part.mesh.indices.size(); t += 3) for (size_t k = 0; k < 3; ++k) {
        const uint32_t a = part.mesh.indices[t + k], b = part.mesh.indices[t + (k + 1) % 3];
        const float y = part.mesh.vertices[a].position.y, z = part.mesh.vertices[b].position.y;
        if (std::max(std::abs(y - low), std::abs(z - low)) < 1e-4f || std::max(std::abs(y - high), std::abs(z - high)) < 1e-4f) continue;
        const auto one = key(a), other = key(b);
        const auto edge = one < other ? std::pair(one, other) : std::pair(other, one);
        if (edge.first == edge.second) continue;
        if (pass == 0) ++times[edge];
        else open += times[edge] == 1;
    }
    return open;
}

static void check_cutting()
{
    const BentPart sleeve = tube("sleeve", 0.075f, 0.0f, 0.45f, 10, 5, {0.03f, 0.05f}, {0.97f, 0.95f}, 0, 1);
    const Pattern p = pattern_of(sleeve.mesh, kSide);
    const std::vector<float> h = heights(p, relief_of(hill, flat, 1));
    Worn w = cut(sleeve, p, {1}, h, {}, {.mistake = g_break});
    const size_t was = sleeve.mesh.indices.size() / 3;
    expect(w.triangles > 2 * was && w.triangles < 40 * was, "the sleeve had " + std::to_string(was) + " triangles and has " + std::to_string(w.triangles));
    const std::vector<vec3> flat_places = shape(w);
    const BentPart cloth = cloth_of(w);
    bool bent_right = true;
    for (const Hold& hold : cloth.holds) bent_right &= std::abs(hold.weights.x + hold.weights.y + hold.weights.z + hold.weights.w - 1) < 1e-5f;
    expect(bent_right, "every corner hangs on its joints with all of its weight");

    // Heights that do not end at the seam, and differ on its two sides.
    std::vector<float> rough;
    for (uint32_t y = 0; y < kSide; ++y) for (uint32_t x = 0; x < kSide; ++x) rough.push_back(2 * hill(vec2(x, y) + 0.5f));
    Worn torn = cut(sleeve, p, {1}, rough, {}, {.mistake = g_break});
    shape(torn);
    const Bends rest{mat4(1), mat4(1)}, elbow{mat4(1), glm::translate(mat4(1), vec3(0, 0.22f, 0)) * glm::rotate(mat4(1), 1.4f, vec3(1, 0, 0)) * glm::translate(mat4(1), vec3(0, -0.22f, 0))};
    const auto open = [&](const Worn& sewn, const Bends& pose) { return cracks(cloth_of(sewn), pose, 0, 0.45f); };
    expect(open(w, rest) + open(w, elbow) + open(torn, rest) + open(torn, elbow) == 0, "no gap at the seam, straight and bent: " + std::to_string(open(w, rest)) + ", " + std::to_string(open(w, elbow)) + "; with folds across it " + std::to_string(open(torn, rest)) + ", " + std::to_string(open(torn, elbow)));

    // Between its corners the cloth must be where the relief says, too.
    double worst = 0, sum = 0, all = 0;
    for (size_t t = 0; t < cloth.mesh.indices.size(); t += 3) {
        const Vertex* c[3];
        for (size_t k = 0; k < 3; ++k) c[k] = &cloth.mesh.vertices[cloth.mesh.indices[t + k]];
        const vec3 at = (c[0]->position + c[1]->position + c[2]->position) / 3.0f;
        const glm::ivec2 pixel = glm::ivec2((c[0]->uv + c[1]->uv + c[2]->uv) / 3.0f * static_cast<float>(kSide));
        const double off = std::abs(static_cast<double>(glm::length(vec2(at.x, at.z)) - 0.075f - h[static_cast<size_t>(pixel.y) * kSide + static_cast<size_t>(pixel.x)]));
        worst = std::max(worst, off), sum += off, ++all;
    }
    expect(sum / all < 0.0015 && worst < 0.006, "in the middle of triangles it is off by " + mm(static_cast<float>(sum / all)) + ", at most " + mm(static_cast<float>(worst)));
    bool same_light = true;
    for (const Vertex& v : cloth.mesh.vertices) same_light &= std::abs(v.normal.y) < 0.02f;
    expect(same_light, "and the normals know nothing of folds, since the relief shows them already");
}

static void check_layers()
{
    // A skirt from the waist to the knees, and a jacket above its upper half, 5 mm away. When an arm goes up, so does the jacket.
    BentPart both = tube("clothes", 0.150f, 0.10f, 0.72f, 14, 9, {0.02f, 0.02f}, {0.98f, 0.48f}, 0, 0);
    const BentPart jacket = tube("clothes", 0.155f, 0.36f, 0.80f, 14, 6, {0.02f, 0.52f}, {0.98f, 0.98f}, 1, 1);
    append(both.mesh, jacket.mesh);
    both.holds.insert(both.holds.end(), jacket.holds.begin(), jacket.holds.end());
    const Pattern p = pattern_of(both.mesh, kSide);
    std::vector<float> h = heights(p, relief_of(hill, flat, 1));
    for (size_t i = 0; i < h.size(); ++i) h[i] *= p.of_pixel[i] == 1 ? 1.0f : -1.0f;       // where the skirt goes out, the jacket goes in
    const auto pose = [](float up, float closer) { return Bends{mat4(1), glm::translate(mat4(1), vec3(closer, up, 0))}; };
    const std::vector<Bends> poses{pose(0, 0), pose(0.02f, 0.002f), pose(0.08f, 0)};

    Worn w = cut(both, p, {1, 1}, h, {});
    const std::vector<Layered> layers = layers_of(w, g_break);
    size_t right = 0;
    for (const Layered& l : layers) right += (w.piece[l.corner] == w.piece[0]) == l.below;
    expect(layers.size() > 50 && right == layers.size(), std::to_string(right) + " of " + std::to_string(layers.size()) + " places know that the skirt is worn below the jacket");
    if (g_break != kBreakThrough) keep_apart(w, layers, poses);
    const std::vector<vec3> flat_places = shape(w);
    const Through through = comes_through(w, flat_places, layers, poses).at(0);
    expect(through.metres < 0.003f, "the skirt comes out through the jacket by " + mm(through.metres));
    float folds = 0;
    for (size_t i = 0; i < w.corners; ++i) if (flat_places[i].y < 0.3f) folds = std::max(folds, std::abs(w.height[w.point[i]]));
    expect(folds > 0.003f, "below the jacket it has all its folds: " + mm(folds));


    // A skirt that is no cloth: a tin one. The jacket has to make room for it.
    Worn tin = cut(both, p, {0, 1}, h, {});
    keep_apart(tin, layers_of(tin), poses);
    const std::vector<vec3> tin_flat = shape(tin);
    float moved = 0;
    for (size_t i = 0; i < tin.corners; ++i) if (tin.piece[i] == 0) moved = std::max(moved, glm::distance(tin_flat[i], tin.part.mesh.vertices[i].position));
    expect(moved == 0 && comes_through(tin, tin_flat, layers_of(tin), poses).at(0).metres < 0.003f, "what is no cloth is pressed in by " + mm(moved) + " by what is worn above it");

    // A leg of two pieces that are sewn together at the knee: neither is worn above the other.
    BentPart leg = tube("leg", 0.080f, 0.25f, 0.50f, 12, 3, {0.02f, 0.02f}, {0.98f, 0.48f}, 0, 0);
    const BentPart lower = tube("leg", 0.080f, 0.00f, 0.25001f, 12, 3, {0.02f, 0.52f}, {0.98f, 0.98f}, 0, 0);
    append(leg.mesh, lower.mesh);
    leg.holds.insert(leg.holds.end(), lower.holds.begin(), lower.holds.end());
    const Pattern q = pattern_of(leg.mesh, kSide);
    const size_t taken = layers_of(cut(leg, q, {1, 1}, heights(q, relief_of(hill, flat, 1)), {}), g_break).size();
    expect(taken == 0, "two pieces that are sewn together are taken for two layers in " + std::to_string(taken) + " places");

    // If the lower one is a boot, not a corner of it moves, and none is added.
    Worn booted = cut(leg, q, {1, 0}, heights(q, relief_of(hill, flat, 1)), {}, {.mistake = g_break});
    shape(booted);
    const BentPart after = cloth_of(booted);
    size_t of_boot = 0;
    for (const Vertex& v : after.mesh.vertices) of_boot += std::any_of(lower.mesh.vertices.begin(), lower.mesh.vertices.end(), [&](const Vertex& b) { return b.position == v.position && b.uv == v.uv; });
    const size_t added = static_cast<size_t>(std::count_if(after.mesh.vertices.begin(), after.mesh.vertices.end(), [](const Vertex& v) { return v.uv.y > 0.5f; })) - of_boot;
    expect(of_boot == lower.mesh.vertices.size() && added == 0, std::to_string(of_boot) + " of " + std::to_string(lower.mesh.vertices.size()) + " corners of a boot are where they were, and " + std::to_string(added) + " are new");
}

int main(int argc, char** argv)
{
    if (argc > 1) g_break = static_cast<uint32_t>(std::atoi(argv[1]));
    check_relief();
    check_cutting();
    check_layers();
    std::printf("%d failed\n", g_failures);
    return g_failures != 0;
}
