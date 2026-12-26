// Round things from few triangles (base/roundness.h, shaders/roundness.slang) without a GPU: how far the smooth surface lies above a triangle, on balls
// and pillars where everybody can work it out; the same from the shader and from the processor; which meshes count as coarse; and the marks of the
// G-buffer (shaders/surface_mark.slang), one test for each meaning.
//   test_roundness                    all tests
//   test_roundness look <file.gltf>   what is coarse in it, and by how much
#include "base/log.h"
#include "base/roundness.h"
#include "base/tests/cpu_shader.h"

#include <cstdio>
#include <limits>
#include <random>
#include <string>
#include <vector>

extern "C" void ask_rise(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void ask_mark(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

using glm::dvec3;

int g_failures = 0;
void expect(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "  ok" : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}
std::string text(const char* format, auto... values)
{
    char line[320];
    std::snprintf(line, sizeof(line), format, values...);
    return line;
}

// Must match roundness.slang and surface_mark.slang.
enum Mistake : uint32_t { kNothingRound = 780, kAlwaysLifted = 781, kEdgesToo = 782, kParabolaAlone = 783, kLeaningIsRound = 785 };
enum Kind : uint32_t { kOrdinary, kCoarse, kRisen, kSkinless, kClearBody };

struct Asked {
    glm::vec4 corners[3], normals[3];
    glm::vec4 plane = {0, 1, 0, 0};
    glm::vec4 to_sun = {0, 1, 0, 0};
    glm::vec4 mark = {};
};
struct Answer {
    float rise, towards, grazes, number;
};
struct Read {
    float kind, material, rise, behind_window;
};
struct Probe {
    const Asked* asked = nullptr;
    Answer* answers = nullptr;
    const float* numbers = nullptr;
    Read* read = nullptr;
};

// The entries work through rows of 1024, eight rows at a time.
uint32_t rows_for(size_t count) { return static_cast<uint32_t>((count + 8191) / 8192 * 8); }
std::vector<Answer> ask(std::vector<Asked> asked)
{
    const size_t wanted = asked.size();
    const uint32_t rows = rows_for(wanted);
    asked.resize(size_t{rows} * 1024, asked.empty() ? Asked{} : asked.back());
    std::vector<Answer> answers(asked.size());
    const Probe push = {.asked = asked.data(), .answers = answers.data()};
    const void* globals = &push;
    cpu_dispatch(ask_rise, {1024, rows}, [&](const auto& go) { go(&globals); });
    answers.resize(wanted);
    return answers;
}
std::vector<Read> read(std::vector<float> numbers)
{
    const size_t wanted = numbers.size();
    const uint32_t rows = rows_for(wanted);
    numbers.resize(size_t{rows} * 1024);
    std::vector<Read> out(numbers.size());
    const Probe push = {.numbers = numbers.data(), .read = out.data()};
    const void* globals = &push;
    cpu_dispatch(ask_mark, {1024, rows}, [&](const auto& go) { go(&globals); });
    out.resize(wanted);
    return out;
}

// ---- One triangle -----------------------------------------------------------------------

struct Triangle {
    dvec3 corners[3], normals[3];
    dvec3 plane() const { return glm::normalize(glm::cross(corners[1] - corners[0], corners[2] - corners[0])); }
    dvec3 at(double b, double c) const { return corners[0] * (1 - b - c) + corners[1] * b + corners[2] * c; }
};
double rise(const Triangle& t, dvec3 place)
{
    const dvec3 seen[3] = {t.corners[0] - place, t.corners[1] - place, t.corners[2] - place};
    return round_rise(seen, t.normals, t.plane());
}
Asked asked_for(const Triangle& t, dvec3 place, uint32_t mistake = 0)
{
    Asked a;
    for (int i = 0; i < 3; ++i) a.corners[i] = glm::vec4(glm::vec3(t.corners[i] - place), 0), a.normals[i] = glm::vec4(glm::vec3(t.normals[i]), 0);
    a.plane = glm::vec4(glm::vec3(t.plane()), static_cast<float>(mistake));
    return a;
}
// Of a ball of radius 1 around the origin, about `degrees` across.
Triangle on_ball(double degrees, std::mt19937& random)
{
    std::normal_distribution<double> any;
    const dvec3 middle = glm::normalize(dvec3(any(random), any(random), any(random)));
    const dvec3 x = glm::normalize(glm::cross(middle, std::abs(middle.x) < 0.5 ? dvec3(1, 0, 0) : dvec3(0, 1, 0))), y = glm::cross(middle, x);
    const double turn = any(random), out = std::tan(glm::radians(degrees / 2) * 1.1547);
    Triangle t;
    for (int i = 0; i < 3; ++i) {
        const double a = turn + i * glm::radians(120.0);
        t.corners[i] = t.normals[i] = glm::normalize(middle + (x * std::cos(a) + y * std::sin(a)) * out);
    }
    return t;
}

// A ray that starts above the ball meets nothing of it, whatever other triangles stand there: the ball bounds them. So the rise has to reach the ball
// itself, and should not go far beyond. Distances to the planes at the corners are taken along their own normals, which lean: on very coarse balls
// that is some per cent less than along the triangle's.
void test_ball()
{
    std::mt19937 random(5);
    std::uniform_real_distribution<double> share(0, 1);
    for (const double degrees : {10.0, 25.0, 40.0}) {
        double least = 1e9, most = 0, highest = 0;
        for (int i = 0; i < 4000; ++i) {
            const Triangle t = on_ball(degrees, random);
            double b = share(random), c = share(random);
            if (b + c > 1) b = 1 - b, c = 1 - c;
            if (std::min({b, c, 1 - b - c}) < 0.02) continue;
            const dvec3 place = t.at(b, c), n = t.plane();
            const double along = glm::dot(place, n), needed = -along + std::sqrt(along * along + 1 - glm::dot(place, place));     // to the ball
            const double given = rise(t, place);
            least = std::min(least, given / needed), most = std::max(most, given / needed), highest = std::max(highest, needed);
        }
        expect(least > (degrees > 30 ? 0.95 : 1.0) && most < 2.2, text("ball of triangles %2.0f degrees wide: %.3f to %.3f times the way to the ball, which is at most %.4f radii", degrees, least, most, highest));
    }
}

// Things without a roundness: not a hair's breadth.
void test_flat()
{
    std::mt19937 random(6);
    std::uniform_real_distribution<double> any(-3, 3), share(0, 1);
    double most = 0;
    float most_shader = 0;
    std::vector<Asked> asked;
    for (int i = 0; i < 5000; ++i) {
        Triangle t;
        for (dvec3& p : t.corners) p = {any(random), any(random), any(random)};
        for (dvec3& n : t.normals) n = t.plane();
        const double b = share(random), c = share(random) * (1 - b);
        most = std::max(most, rise(t, t.at(b, c)));
        asked.push_back(asked_for(t, t.at(b, c)));
    }
    for (const Answer& a : ask(asked)) most_shader = std::max(most_shader, a.rise);
    expect(most < 1e-12 && most_shader < 5e-6f, text("flat triangles of 3 m: at most %.1e m, in the shader %.1e m, where a ray starts 1e-4 m above them", most, most_shader));
}

// An edge that somebody has shaded round: the sides of a box with the normals of a ball.
void test_edges()
{
    Triangle side = {.corners = {{-0.5, -0.5, 0.5}, {0.5, -0.5, 0.5}, {0.5, 0.5, 0.5}}};
    for (int i = 0; i < 3; ++i) side.normals[i] = glm::normalize(side.corners[i]);
    const dvec3 place = side.at(0.4, 0.3);
    const float mistaken = ask({asked_for(side, place, kEdgesToo)})[0].rise;
    expect(rise(side, place) == 0 && ask({asked_for(side, place)})[0].rise == 0, "the side of a box with the normals of a ball is no roundness");
    expect(mistaken > 0.1f, text("782: it is taken for one, %.2f m high", mistaken));
    // Normals that all lean the same way: somebody wanted the light so, but nothing bends.
    Triangle leaning = side;
    for (dvec3& n : leaning.normals) n = glm::normalize(dvec3(0, 0.6, 1));
    expect(rise(leaning, place) < 1e-12 && ask({asked_for(leaning, place)})[0].rise < 1e-6f, "a flat sheet with leaning normals is no roundness either");
    expect(ask({asked_for(leaning, place, kLeaningIsRound)})[0].rise > 0.1f, text("785: it is taken for one, %.2f m high", ask({asked_for(leaning, place, kLeaningIsRound)})[0].rise));
    // Nor does it begin with a jump: corners that lean more and more.
    double before = 0, jump = 0, top = 0;
    for (double degrees = 0; degrees < 60; degrees += 0.05) {
        Triangle t = side;
        for (dvec3& n : t.normals) n = glm::normalize(dvec3(0, 0, 1) + glm::normalize(dvec3(n.x, n.y, 0)) * std::tan(glm::radians(degrees)));
        const double now = rise(t, place);
        jump = std::max(jump, std::abs(now - before)), top = std::max(top, now), before = now;
    }
    expect(jump < 0.01 * top, text("from round to edge without a jump: 0.05 degrees change it by at most %.4f of %.3f m", jump, top));
}

// A saddle, bent up one way and down the other: one of the three planes always lies too low, unless it is moved up.
void test_saddle()
{
    const auto on = [](double x, double y) { return dvec3(x, y, 0.5 * (y * y - x * x)); };
    const auto normal = [](double x, double y) { return glm::normalize(dvec3(x, -y, 1)); };
    std::vector<Asked> right, wrong;
    int lifted = 0, needing = 0;
    std::mt19937 random(8);
    std::uniform_real_distribution<double> share(0, 1), any(-0.2, 0.2);
    for (int i = 0; i < 4000; ++i) {
        Triangle t;
        double at[3][2];
        for (int k = 0; k < 3; ++k) at[k][0] = any(random), at[k][1] = any(random), t.corners[k] = on(at[k][0], at[k][1]), t.normals[k] = normal(at[k][0], at[k][1]);
        if (glm::dot(glm::cross(t.corners[1] - t.corners[0], t.corners[2] - t.corners[0]), dvec3(0, 0, 1)) < 0) std::swap(t.corners[1], t.corners[2]), std::swap(t.normals[1], t.normals[2]);
        if (glm::length(glm::cross(t.corners[1] - t.corners[0], t.corners[2] - t.corners[0])) < 0.01) continue;
        const double b = share(random), c = share(random) * (1 - b);
        const dvec3 place = t.at(b, c), surface = on(place.x, place.y);
        const double needed = glm::dot(surface - place, t.plane());
        right.push_back(asked_for(t, place)), wrong.push_back(asked_for(t, place, kParabolaAlone));
        if (needed < 0.002) continue;               // elsewhere the surface lies below the triangle or hardly above it
        ++needing;
        if (rise(t, place) >= 0.97 * needed) ++lifted;
    }
    expect(needing > 300 && lifted > 0.98 * needing, text("a saddle: %d of %d places are lifted to its surface", lifted, needing));
    // Where it lies below the triangle, the triangles beside it stand in the sun's way all the same.
    int kept = 0, missed = 0;
    const std::vector<Answer> a = ask(right), b = ask(wrong);
    for (size_t i = 0; i < a.size(); ++i) kept += a[i].rise > 0.001f, missed += a[i].rise > 0.001f && b[i].rise < 0.0001f;
    expect(kept > int(a.size()) / 2 && missed > kept / 5, text("of %zu places %d are lifted by more than a millimetre; 783: %d of these are not lifted at all", a.size(), kept, missed));
}

// The shader and the processor, which were written in two ways, on any triangles at all.
void test_both_ways()
{
    std::mt19937 random(7);
    std::uniform_real_distribution<double> share(0, 1);
    std::normal_distribution<double> any;
    std::vector<Asked> asked;
    std::vector<double> right;
    for (int i = 0; i < 20000; ++i) {
        Triangle t = on_ball(5 + 50 * share(random), random);
        for (dvec3& n : t.normals) n = glm::normalize(n + 0.25 * dvec3(any(random), any(random), any(random)));
        const double b = share(random), c = share(random) * (1 - b);
        asked.push_back(asked_for(t, t.at(b, c)));
        right.push_back(rise(t, t.at(b, c)));
    }
    const std::vector<Answer> answers = ask(asked);
    double worst = 0;
    int lifted = 0;
    for (size_t i = 0; i < right.size(); ++i) worst = std::max(worst, std::abs(answers[i].rise - right[i])), lifted += right[i] > 0;
    expect(worst < 1e-5 && lifted > 5000, text("shader and processor: at most %.1e apart on 20000 triangles, %d of them round", worst, lifted));
}

// Which rays are lifted: full where the sun grazes the triangle, nothing from 30 degrees on, and no jump between.
void test_towards_sun()
{
    Triangle t = {.corners = {{-0.1, 0, 0.1}, {0.1, 0, 0.1}, {0, 0, -0.1}}};
    for (int i = 0; i < 3; ++i) t.normals[i] = glm::normalize(dvec3(0, 1, 0) + 2.0 * t.corners[i]);
    std::vector<Asked> asked, wrong;
    std::vector<double> heights;
    for (double degrees = -60; degrees <= 60; degrees += 0.1) {
        Asked a = asked_for(t, {0, 0, 0});
        a.to_sun = glm::vec4(static_cast<float>(std::cos(glm::radians(degrees))), static_cast<float>(std::sin(glm::radians(degrees))), 0, 0);
        asked.push_back(a), heights.push_back(std::sin(glm::radians(degrees)));
        a.plane.w = kAlwaysLifted;
        wrong.push_back(a);
    }
    const std::vector<Answer> answers = ask(asked);
    double jump = 0, apart = 0;
    bool asks = true, high = true;
    for (size_t i = 0; i < answers.size(); ++i) {
        const Answer& a = answers[i];
        if (i > 0) jump = std::max(jump, double(std::abs(a.towards - answers[i - 1].towards)) / a.rise);
        apart = std::max(apart, std::abs(a.towards - round_rise_towards(a.rise, heights[i])));
        if (heights[i] < 0.0) asks = asks && a.grazes == 0;      // the normal of the whole triangle looks up: the sun stands behind the surface as well
        if (heights[i] > 0.01 && heights[i] < 0.49) asks = asks && a.grazes == 1;
        if (heights[i] > 0.501) high = high && a.grazes == 0 && a.towards == 0;
    }
    expect(asks && high, "asked for where the sun grazes the triangle, not where it stands high or behind the surface");
    expect(jump < 0.01, text("0.1 degrees change it by at most %.4f of the whole", jump));
    expect(apart < 1e-7, text("shader and processor fade it alike: %.1e", apart));
    expect(ask(wrong).back().towards > 0 && ask(wrong).back().grazes == 1, "781: lifted however high the sun stands");
}

// ---- Which meshes are coarse ---------------------------------------------------------------

// A pillar of so many sides, a flat floor and leaves, as a file would bring them.
ModelData a_pillar(int sides, float radius)
{
    ModelData data;
    data.materials.resize(5);
    data.materials[1].leaf = 0.5f, data.materials[2].bare = true, data.materials[3].pane = 1.5f, data.materials[4].clear = 1.5f;
    for (int i = 0; i <= sides; ++i) {
        const float a = glm::radians(360.0f * static_cast<float>(i) / static_cast<float>(sides));
        const glm::vec3 n = {std::sin(a), 0, std::cos(a)};
        for (const float y : {0.0f, 1.0f}) data.vertices.push_back({.position = n * radius + glm::vec3(0, y, 0), .u = 0, .normal = n, .v = 0, .tangent = {1, 0, 0, 1}});
    }
    for (int i = 0; i < sides; ++i) for (const int c : {0, 2, 3, 0, 3, 1}) data.indices.push_back(static_cast<uint32_t>(2 * i + c));
    data.primitives.push_back({.first_index = 0, .index_count = static_cast<uint32_t>(data.indices.size()), .first_vertex = 0, .vertex_count = static_cast<uint32_t>(data.vertices.size()), .material = 0});
    data.primitives[0].rise = coarse_rise(data.vertices, data.indices);
    data.instances.push_back({0, glm::mat4(1.0f)});
    return data;
}
bool counts(ModelData data, float scale = 1.0f, uint32_t material = 0)
{
    data.primitives[0].material = material;
    data.instances[0].world = glm::scale(glm::mat4(1.0f), glm::vec3(scale));
    return is_coarse(data, data.instances[0]);
}
void test_which()
{
    const ModelData eight = a_pillar(8, 0.3f), many = a_pillar(400, 0.3f), thin = a_pillar(8, 0.0005f);
    // Between two corners of a circle the arc stands above the line by r (1 - cos 22.5 degrees), and tangents meet higher still.
    const float arc = 0.3f * (1 - std::cos(glm::radians(22.5f)));
    expect(eight.primitives[0].rise > arc * 0.9f && eight.primitives[0].rise < arc * 2.5f, text("a pillar of eight sides, 30 cm thick: %.1f mm, where the arc rises %.1f mm", eight.primitives[0].rise * 1000, arc * 1000));
    expect(counts(eight), "it is coarse");
    expect(!counts(many), text("one of 400 sides is not: %.4f mm", many.primitives[0].rise * 1000));
    expect(!counts(thin), text("nor is a wire of 1 mm: %.4f mm", thin.primitives[0].rise * 1000));
    expect(counts(thin, 100.0f) && !counts(eight, 0.001f), "what counts is the size in the world");
    expect(!counts(eight, 1, 1) && !counts(eight, 1, 2) && !counts(eight, 1, 3) && !counts(eight, 1, 4), "leaves, bare things, panes and clear bodies never count: their pixels have another mark");
    // A wall with a round edge: the edge is a tenth of it.
    ModelData wall = eight;
    const auto first = static_cast<uint32_t>(wall.vertices.size());
    for (const glm::vec3 p : {glm::vec3(0, 0, 0), glm::vec3(4, 0, 0), glm::vec3(4, 4, 0), glm::vec3(0, 4, 0)}) wall.vertices.push_back({.position = p, .u = 0, .normal = {0, 0, 1}, .v = 0, .tangent = {1, 0, 0, 1}});
    for (const uint32_t c : {0, 1, 2, 0, 2, 3}) wall.indices.push_back(first + c);
    expect(coarse_rise(wall.vertices, wall.indices) == 0 && coarse_rise(wall.vertices, wall.indices, 0.1f) > 0.02f, "a wall of which a tenth is round is not coarse");
    ModelData turned = eight;
    for (ModelVertex& v : turned.vertices) v.normal = -v.normal;
    expect(std::abs(coarse_rise(turned.vertices, turned.indices) - eight.primitives[0].rise) < 1e-6f, "it does not matter which way round the corners go");
    expect(coarse_rise({}, {}) == 0, "a mesh of nothing is not coarse");
    ModelData broken = eight;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    broken.vertices[0].normal = {nan, nan, nan}, broken.vertices[2].position = {nan, 0, 0}, broken.vertices[5].position = broken.vertices[4].position;
    expect(std::isfinite(coarse_rise(broken.vertices, broken.indices)), "numbers that are none do no harm");
}

// ---- Marks ---------------------------------------------------------------------------------

struct Said {
    Kind kind = kOrdinary;
    uint32_t material = 0;
    float rise = 0;
    bool behind_window = false;
};
// Written by the shader, kept by an image of half floats.
std::vector<float> written(const std::vector<Said>& said)
{
    std::vector<Asked> asked(said.size());
    for (size_t i = 0; i < said.size(); ++i) asked[i].mark = {static_cast<float>(said[i].kind), static_cast<float>(said[i].material), said[i].rise, said[i].behind_window ? 1.0f : 0.0f};
    std::vector<float> numbers;
    for (const Answer& a : ask(asked)) numbers.push_back(as_stored(a.number, CpuFormat::Half));
    return numbers;
}
// How many do not come back as they were said; the rise may be off by a share of 0.002.
int lost(const std::vector<Said>& said)
{
    const std::vector<Read> back = read(written(said));
    int wrong = 0;
    for (size_t i = 0; i < said.size(); ++i) {
        const Said& s = said[i];
        const Read& r = back[i];
        const bool right = r.kind == static_cast<float>(s.kind) && r.material == static_cast<float>(s.material) && (r.behind_window > 0) == s.behind_window &&
                           std::abs(r.rise - s.rise) <= 0.002f * std::max(s.rise, 0.001f);
        wrong += !right;
    }
    return wrong;
}
void test_marks()
{
    expect(written({{kOrdinary}})[0] == 1.0f && lost({{kOrdinary}}) == 0, "an ordinary surface is a 1, as it always was");
    expect(lost({{kCoarse}}) == 0, "a coarse mesh whose rise nobody has found yet");
    std::vector<Said> rises, skinless, clear;
    for (float height = 0; height < 0.49f; height += 0.0007f) rises.push_back({.kind = kRisen, .rise = height});
    expect(lost(rises) == 0, "a rise from 0 to 0.49 m");
    const Read highest = read(written({{.kind = kRisen, .rise = 7}}))[0];
    expect(highest.kind == static_cast<float>(kRisen) && highest.rise > 0.48f, "more than that is as much as can be said, and no other kind");
    for (uint32_t material = 0; material < 2048; ++material) skinless.push_back({.kind = kSkinless, .material = material});
    expect(lost(skinless) == 0, "a leaf or something bare, of the first 2048 materials");
    for (uint32_t material = 0; material < 1022; ++material) for (const bool window : {false, true}) clear.push_back({.kind = kClearBody, .material = material, .behind_window = window});
    expect(lost(clear) == 0, "glass or water, of the first 1022 materials, before a window pane and behind it");
}

// ---- To look at -----------------------------------------------------------------------------

int look(const char* file)
{
    ModelData data;
    if (!model_load(file, data)) return 1;
    std::vector<bool> placed(data.primitives.size());
    std::printf("what rises so many mm over a twentieth, a tenth, ... of it\n   5 %%   10 %%   15 %%   20 %%   25 %%   30 %%   40 %%\n");
    for (const NodeData& node : data.nodes) {
        const MeshRange& mesh = data.meshes[node.mesh];
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            const Instance& instance = data.instances[node.first_instance + i];
            const Primitive& p = data.primitives[instance.primitive];
            if (placed[instance.primitive] || !may_be_coarse(data.materials[p.material])) continue;
            placed[instance.primitive] = true;
            for (const float share : {0.05f, 0.1f, 0.15f, 0.2f, 0.25f, 0.3f, 0.4f}) {
                std::printf("%6.2f ", 1000 * coarse_rise(std::span(data.vertices).subspan(p.first_vertex, p.vertex_count), std::span(data.indices).subspan(p.first_index, p.index_count), share));
            }
            std::printf(" %s %s, %s\n", is_coarse(data, instance) ? "coarse" : "      ", node.name.c_str(), data.materials[p.material].name.c_str());
        }
    }
    say_what_is_coarse(data);
    return 0;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc == 3 && std::string(argv[1]) == "look") return look(argv[2]);
    test_ball();
    test_flat();
    test_edges();
    test_saddle();
    test_both_ways();
    test_towards_sun();
    test_which();
    test_marks();
    std::printf("%d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
