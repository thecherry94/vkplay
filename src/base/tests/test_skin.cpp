// Skins without a GPU: loading them from honest and hostile files, and where
// every vertex ends up, compared with double precision and with rigid objects.
#include "base/moving.h"
#include "base/skin.h"
#include "base/tests/gltf_file.h"
#include "base/tests/skin_on_cpu.h"
#include "base/vertex_pack.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <random>

static int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

// A strip of 1 m by 1 m, three rows of two vertices, on two joints. Node 0
// shows it, 1 is the lower joint, 2 the upper one, half a metre above and a
// child of 1. The lowest row hangs on 1, the highest on 2, the middle on both.
struct SkinFile : MovingFile {
    std::string skins;
    std::vector<float> joints = {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    std::vector<float> weights = {1, 0, 0, 0, 1, 0, 0, 0, .5f, .5f, 0, 0, .5f, .5f, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    std::string more_nodes;
    bool inverse = true;

    SkinFile()
    {
        static_cast<File&>(*this) = File{};
        nodes = R"({"mesh":0,"skin":0,"translation":[5,5,5]},{"children":[2],"translation":[1,0,0]},{"translation":[0,0.5,0]})";
        scene = "0,1";
    }
    SkinFile& finish(const std::string& skin_joints = "1,2")
    {
        std::vector<float> places, normals;
        for (int row = 0; row < 3; ++row) {
            for (float x : {0.0f, 1.0f}) {
                places.insert(places.end(), {x, 0.5f * static_cast<float>(row), 0});
                normals.insert(normals.end(), {0, 0, 1});
            }
        }
        attribute("POSITION", floats(places, 3)).attribute("NORMAL", floats(normals, 3));
        std::vector<uint8_t> j;
        for (const float joint : joints) j.push_back(static_cast<uint8_t>(joint));
        if (!j.empty()) attribute("JOINTS_0", data(j.data(), j.size(), j.size() / 4, "VEC4", 5121));
        if (!weights.empty()) attribute("WEIGHTS_0", floats(weights, 4));
        primitive({0, 1, 3, 0, 3, 2, 2, 3, 5, 2, 5, 4});
        std::vector<float> ibm = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, -.5f, 0, 1};
        const int m = inverse ? data(ibm.data(), ibm.size() * 4, 2, "MAT4", 5126) : -1;
        skins = "\"skins\":[{\"joints\":[" + skin_joints + "]" + (inverse ? std::format(",\"inverseBindMatrices\":{}", m) : "") + "}],";
        top = skins + top;
        return *this;
    }
    // The upper joint turns by 90 degrees around z within a second.
    SkinFile& bend(int node = 2)
    {
        const int t = floats({0, 1}, 1);
        keys(node, "rotation", t, floats({0, 0, 0, 1, 0, 0, 0.70710678f, 0.70710678f}, 4));
        clip("bend");
        return *this;
    }
};

static bool close(glm::vec3 a, glm::vec3 b, float most = 1e-4f) { return glm::length(a - b) < most; }

static glm::vec3 at(const ModelData& m, uint32_t vertex, uint32_t part = 0) { return m.vertices[m.primitives[m.instances[part].primitive].first_vertex + vertex].position; }

// Joints that nobody moves: an ordinary still mesh, in the shape they give it.
static void test_still()
{
    ModelData m;
    SkinFile f;
    f.nodes = R"({"mesh":0,"skin":0,"translation":[5,5,5]},{"children":[2,3],"translation":[1,0,0]},{"translation":[0,0.5,0],"rotation":[0,0,0.70710678,0.70710678]},{"mesh":0})";
    CHECK(f.finish().load(m));
    CHECK(m.skins.empty() && m.skinned.empty() && m.rest.empty() && m.moving_instances == 0 && m.animation.nodes.empty());
    CHECK(m.nodes.size() == 2 && m.instances.size() == 2);
    if (m.instances.size() != 2) return;
    // The node's own place does not count. The upper joint is at (1, 0.5) and
    // turned: x becomes y, y becomes -x.
    CHECK(close(at(m, 0), {1, 0, 0}) && close(at(m, 1), {2, 0, 0}));
    CHECK(close(at(m, 4), {0.5f, 0.5f, 0}) && close(at(m, 5), {0.5f, 1.5f, 0}));
    CHECK(close(at(m, 3), 0.5f * (glm::vec3(2, 0.5f, 0) + glm::vec3(1, 1.5f, 0))));       // half of each
    CHECK(close(at(m, 5, 1), {1, 1, 0}) && close(glm::vec3(m.instances[1].world[3]), {1, 0, 0}));   // without a skin: untouched
}

static void test_moving()
{
    ModelData m;
    SkinFile f;
    f.nodes += R"(,{"mesh":0,"skin":0},{"mesh":0},{"mesh":0})";
    f.scene = "3,0,1,4,5";
    f.bend();
    f.keys(5, "translation", f.floats({0, 1}, 1), f.floats({0, 0, 0, 1, 0, 0}, 3));
    f.clip("slide");
    CHECK(f.finish().load(m));
    CHECK(m.skins.size() == 1 && m.skinned.size() == 2 && m.rest.size() == 12 && m.weights.size() == 12);
    if (m.skinned.size() != 2 || m.nodes.size() != 4) return;
    // Still, then rigid, then deformed.
    CHECK(m.moving_instances == 3 && m.nodes[0].moving == kNoNode && m.nodes[1].skin == kNoSkin && m.nodes[1].moving != kNoNode);
    CHECK(m.nodes[2].skin == 0 && m.nodes[3].skin == 0 && m.nodes[2].world == glm::mat4(1.0f));
    CHECK(m.skinned[0].primitive != m.skinned[1].primitive && m.nodes[2].mesh != m.nodes[3].mesh && m.nodes[2].mesh != m.nodes[0].mesh);
    CHECK(close(at(m, 5, 2), {2, 1, 0}) && close(at(m, 5, 3), {2, 1, 0}) && close(at(m, 5, 0), {1, 1, 0}));     // at second 0: straight
    CHECK(close(m.rest[5].position, {1, 1, 0}));

    // Where joints put a vertex, against double precision, at many moments.
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    double worst = 0, worst_normal = 0;
    for (int step = 0; step < 40; ++step) {      // at 40 it starts again
        animation_worlds(m.animation, step / 40.0, poses, worlds);
        std::vector<JointMatrix> joints;
        for (size_t i = 0; i < 2; ++i) joints.push_back(joint_matrix(worlds[m.skins[0].joints[i]], m.skins[0].inverse_bind[i]));
        const double angle = std::acos(-1.0) / 2 * step / 40;
        const glm::dvec3 x(std::cos(angle), std::sin(angle), 0), y(-std::sin(angle), std::cos(angle), 0);
        for (uint32_t v = 0; v < 6; ++v) {
            const glm::dvec3 rest(m.rest[v].position), lower = rest + glm::dvec3(1, 0, 0);
            const glm::dvec3 upper = glm::dvec3(1, 0.5, 0) + rest.x * x + (rest.y - 0.5) * y;
            const double share = v < 2 ? 0 : v < 4 ? 0.5 : 1;
            const ModelVertex there = skin_vertex(m.rest[v], m.weights[v], joints, 1);
            worst = std::max(worst, glm::length(glm::dvec3(there.position) - glm::mix(lower, upper, share)));
            worst_normal = std::max(worst_normal, glm::length(glm::dvec3(there.normal) - glm::dvec3(0, 0, 1)));
        }
    }
    std::printf("bending: vertices off by at most %.2g m, normals by %.2g\n", worst, worst_normal);
    CHECK(worst < 2e-5 && worst_normal < 1e-6);
}

// All weight on one joint: a rigid object, also for normals and tangents, and
// however unevenly the joint stretches.
static void test_like_rigid()
{
    std::mt19937 random(7);
    std::normal_distribution<float> any(0, 1);
    double worst = 0, worst_normal = 0, worst_blend = 0;
    for (int i = 0; i < 2000; ++i) {
        glm::mat4 world(1.0f);
        for (int c = 0; c < 4; ++c) world[c] = glm::vec4(any(random), any(random), any(random), c == 3 ? 1.0f : 0.0f);
        const float determinant = glm::determinant(glm::mat3(world));
        if (std::abs(determinant) < 0.05f) continue;
        const JointMatrix joints[2] = {joint_matrix(world, glm::mat4(1.0f)), joint_matrix(world, glm::mat4(1.0f))};
        const float side = skin_side(joints);
        CHECK(side == (determinant < 0 ? -1.0f : 1.0f));
        ModelVertex v = {};
        v.position = {any(random), any(random), any(random)};
        v.normal = glm::normalize(glm::vec3(any(random), any(random), any(random)));
        v.tangent = glm::vec4(glm::normalize(glm::cross(v.normal, glm::vec3(0.3f, 0.5f, 0.8f))), -1.0f);
        SkinWeights one, both;
        const float j[4] = {0, 1, 0, 0}, w1[4] = {1, 0, 0, 0}, w2[4] = {0.3f, 0.7f, 0, 0};
        CHECK(skin_weights(j, w1, one) && skin_weights(j, w2, both));
        const ModelVertex there = skin_vertex(v, one, joints, side), blended = skin_vertex(v, both, joints, side);
        const glm::dmat3 linear(world);
        const glm::dvec3 place = linear * glm::dvec3(v.position) + glm::dvec3(world[3]);
        const glm::dvec3 normal = glm::normalize(glm::transpose(glm::inverse(linear)) * glm::dvec3(v.normal));
        const glm::dvec3 tangent = glm::normalize(linear * glm::dvec3(v.tangent));
        worst = std::max(worst, glm::length(glm::dvec3(there.position) - place));
        worst_normal = std::max({worst_normal, glm::length(glm::dvec3(there.normal) - normal), glm::length(glm::dvec3(there.tangent) - tangent)});
        worst_blend = std::max(worst_blend, double(glm::length(there.position - blended.position)));
        CHECK(there.tangent.w == -side);
    }
    std::printf("one joint: off by %.2g m, directions by %.2g; both joints alike: %.2g m\n", worst, worst_normal, worst_blend);
    CHECK(worst < 1e-5 && worst_normal < 1e-4 && worst_blend < 1e-5);
}

// Joints that mirror: the corners are swapped, so that front stays front, and
// normals still point outwards.
static void test_mirrored()
{
    ModelData m;
    SkinFile f;
    f.nodes = R"({"mesh":0,"skin":0},{"children":[2],"scale":[-1,1,1]},{"translation":[0,0.5,0]})";
    CHECK(f.bend().finish().load(m));
    CHECK(m.skinned.size() == 1 && m.skinned[0].side == -1.0f);
    if (m.skinned.empty()) return;
    const Primitive& p = m.primitives[m.skinned[0].primitive];
    for (uint32_t i = 0; i < p.index_count; i += 3) {
        const ModelVertex *a = &m.vertices[p.first_vertex + m.indices[p.first_index + i]], *b = &m.vertices[p.first_vertex + m.indices[p.first_index + i + 1]],
                          *c = &m.vertices[p.first_vertex + m.indices[p.first_index + i + 2]];
        CHECK(glm::dot(glm::cross(b->position - a->position, c->position - a->position), a->normal) > 0);
    }
}

static void test_weights()
{
    SkinWeights w;
    const float joints[4] = {3, 7, 9, 70000};
    std::mt19937 random(5);
    std::uniform_real_distribution<float> any(0, 1);
    for (int i = 0; i < 10000; ++i) {
        const float in[4] = {any(random), any(random) * (i % 3 == 0), any(random), any(random) * (i % 5 == 0)};
        CHECK(skin_weights(joints, in, w));
        const float sum = in[0] + in[1] + in[2] + in[3];
        CHECK(w.weights[0] + w.weights[1] + w.weights[2] + w.weights[3] == 65535);
        for (int k = 0; k < 4; ++k) CHECK(std::abs(w.weights[k] / 65535.0f - in[k] / sum) < 1e-4f && (w.weights[k] > 0 || w.joints[k] == 0));
    }
    for (const float bad : {0.0f, -1.0f, NAN, INFINITY}) {
        const float in[4] = {bad, 0, 0, 0};
        CHECK(!skin_weights(joints, in, w) && w.weights[0] == 65535 && w.joints[0] == 0);
    }
}

static void test_damaged()
{
    struct Case {
        const char* name;
        std::function<void(SkinFile&)> damage;
        std::string joints;
        bool loads;
        const char* said;
    };
    const Case cases[] = {
        {"a joint too many", [](SkinFile& f) { f.joints[16] = 2; }, "1,2", false, "hangs on joint 2 of 2"},
        {"a joint far too many", [](SkinFile& f) { f.joints[9] = 255; }, "1,2", false, "hangs on joint 255 of 2"},
        {"but without weight", [](SkinFile& f) { f.joints[1] = 255; }, "1,2", true, "deformed by 2 joints"},
        {"no weights", [](SkinFile& f) { f.weights.clear(); }, "1,2", true, "says nothing about its joints"},
        {"weights of 0", [](SkinFile& f) { f.weights.assign(24, 0.0f); }, "1,2", true, "without usable weights"},
        {"weights below 0", [](SkinFile& f) { f.weights[0] = -1; }, "1,2", true, "without usable weights"},
        {"a weight that is no number", [](SkinFile& f) { f.weights[0] = NAN; }, "1,2", false, "impossible value"},
        {"a joint outside the scene", [](SkinFile& f) { f.nodes += ",{}"; }, "1,3", false, "not in the scene"},
        {"more joints than matrices", [](SkinFile& f) { f.nodes += ",{}"; f.scene += ",3"; }, "1,2,3", false, "cannot load"},
        {"no matrices", [](SkinFile& f) { f.inverse = false; }, "1,2", true, "deformed by 2 joints"},
        {"a joint far away", [](SkinFile& f) { f.nodes = R"({"mesh":0,"skin":0},{"children":[2],"translation":[9e8,0,0]},{})"; }, "1,2", false, "impossible position"},
    };
    for (const Case& c : cases) {
        ModelData m;
        SkinFile f;
        f.bend();
        c.damage(f);
        const bool loaded = f.finish(c.joints).load(m);
        if (loaded == c.loads && says(c.said)) continue;
        std::printf("FAIL %s: %s, and it says:\n%s\n", c.name, loaded ? "loaded" : "refused", g_log.c_str());
        ++g_failures;
    }
}

// What the GPU will follow without asking.
static void test_jobs()
{
    ModelData m;
    SkinFile f;
    f.nodes += R"(,{"mesh":0,"skin":0},{"mesh":0})";
    f.scene = "3,0,1,4";
    CHECK(f.bend().finish().load(m));
    PackedVertices packed;
    CHECK(vertices_pack(m, packed) && vertices_problem(m, packed).empty());
    const std::vector<uint32_t> rest = skin_pack(m);
    const std::vector<SkinJob> jobs = skin_jobs(m, packed);
    CHECK(jobs.size() == 2 && skin_problem(m, packed, rest, jobs, 2, 65535) == "");
    if (jobs.size() != 2) return;
    using Damage = std::function<void(std::vector<uint32_t>&, std::vector<SkinJob>&)>;
    const std::pair<const char*, Damage> damages[] = {
        {"writes behind its part", [](auto&, auto& j) { ++j[1].count; }},
        {"writes another's positions", [](auto&, auto& j) { j[1].first_vertex = j[0].first_vertex; }},
        {"writes a still part", [](auto&, auto& j) { j[0].first_vertex = 0; }},
        {"writes other attributes", [](auto&, auto& j) { j[0].first_attribute += 3; }},
        {"wrong size of the attributes", [](auto&, auto& j) { j[0].attribute_words = 4; }},
        {"reads other vertices", [](auto&, auto& j) { j[1].first_rest = 0; }},
        {"joints behind the end", [](auto&, auto& j) { j[1].first_joint = 1; }},
        {"no joints", [](auto&, auto& j) { j[0].joint_count = 0; }},
        {"a joint that does not exist", [](auto& r, auto&) { r[5] = 2; }},
        {"another one", [](auto& r, auto&) { r[9 * 11 + 6] = 7u << 16; }},
        {"a job is missing", [](auto&, auto& j) { j.pop_back(); }},
        {"vertices are missing", [](auto& r, auto&) { r.pop_back(); }},
        {"a side of 0", [](auto&, auto& j) { j[0].side = 0; }},
        {"two write the same", [](auto&, auto& j) { j[1] = j[0]; }},
    };
    for (const auto& [name, damage] : damages) {
        std::vector<uint32_t> r = rest;
        std::vector<SkinJob> j = jobs;
        damage(r, j);
        if (!skin_problem(m, packed, r, j, 2, 65535).empty()) continue;
        std::printf("FAIL not noticed: %s\n", name);
        ++g_failures;
    }
    CHECK(!skin_problem(m, packed, rest, jobs, 1, 65535).empty() && !skin_problem(m, packed, rest, jobs, 2, 0).empty());
    CHECK(!joint_usable({{glm::vec4(NAN), glm::vec4(0), glm::vec4(0)}}) && !joint_usable({{glm::vec4(0), glm::vec4(1e8f), glm::vec4(0)}}));
}

// The shader, frame after frame, against plain C++. And everything else that
// follows from the joints: how far vertices have come, and the boxes.
static void test_shader()
{
    ModelData m;
    SkinFile f;
    f.nodes = R"({"mesh":0,"skin":0},{"children":[2],"translation":[1,0,0]},{"translation":[0,0.5,0],"scale":[1,2,0.5]},{"mesh":0,"skin":0},{"mesh":0})";
    f.scene = "3,0,1,4";
    CHECK(f.bend().finish().load(m));
    PackedVertices packed;
    CHECK(vertices_pack(m, packed));
    const std::vector<uint32_t> rest = skin_pack(m), loaded = packed.words;
    const std::vector<SkinJob> jobs = skin_jobs(m, packed);
    std::vector<ModelDraw> draws = model_draws(m);
    MovingScene scene = moving_scene(m, std::vector<GpuInstance>(m.moving_instances), draws);
    CHECK(scene.first_deformed == 0 && scene.boxes.size() == 2 && scene.joints.size() == 2);
    CHECK(skin_problem(m, packed, rest, jobs, 2, 65535).empty());
    if (g_failures > 0) return;

    std::vector<glm::vec3> ways, before(m.rest.size());
    std::mt19937 random(11);
    std::uniform_real_distribution<double> moment(0, 1);
    double worst = 0, worst_normal = 0, now = 0, outside = -1e9;
    uint32_t bent = 0;
    for (int frame = 0; frame < 300; ++frame) {
        const bool rests = frame % 5 == 4;                  // the same moment again
        if (!rests) now = moment(random);
        moving_step(scene, now, frame == 0);
        moving_draws(scene, draws);
        CHECK((scene.bent == bent) == rests);
        bent = scene.bent;
        skin_on_cpu(jobs, rest, scene.joints, packed.words, ways, frame == 0);
        for (size_t n = 0; n < jobs.size(); ++n) {
            const SkinnedPart& part = m.skinned[n];
            const Primitive& p = m.primitives[part.primitive];
            const ModelDraw& draw = draws[scene.parts[scene.first_deformed + n].draw];
            for (uint32_t i = 0; i < p.vertex_count; ++i) {
                const uint32_t number = part.first_rest + i;
                const ModelVertex wanted = skin_vertex(m.rest[number], m.weights[number], scene.joints, part.side);
                const ModelVertex there = vertex_unpack(packed, p, packed.parts[part.primitive], i);
                worst = std::max(worst, double(glm::length(there.position - wanted.position)));
                worst_normal = std::max({worst_normal, double(glm::length(there.normal - wanted.normal)),
                                         double(glm::length(glm::vec3(there.tangent) - glm::vec3(wanted.tangent)))});
                CHECK(there.tangent.w == wanted.tangent.w && there.u == m.rest[number].u);
                CHECK(ways[number] == (frame == 0 || rests ? glm::vec3(0) : there.position - before[number]));
                before[number] = there.position;
                for (int c = 0; c < 3; ++c) outside = std::max({outside, double(draw.min[c] - there.position[c]), double(there.position[c] - draw.max[c])});
            }
        }
    }
    std::printf("shader: vertices off by at most %.2g m, directions by %.2g; closest to its box's side %.2g m\n", worst, worst_normal, -outside);
    CHECK(worst < 1e-6 && worst_normal < 2e-4 && outside < 0);

    // Nothing but the deformed vertices has been written, and of their
    // attributes only the directions.
    std::vector<bool> mine(packed.words.size());
    for (const SkinJob& j : jobs) {
        for (uint32_t i = 0; i < j.count; ++i) {
            for (uint32_t k = 0; k < 3; ++k) mine[(j.first_vertex + i) * 3 + k] = true;
            for (uint32_t k = 0; k < 2; ++k) mine[j.first_attribute + i * j.attribute_words + k] = true;
        }
    }
    for (size_t i = 0; i < mine.size(); ++i) CHECK(mine[i] || packed.words[i] == loaded[i]);

    // The mistakes make a difference, each its own.
    const auto difference = [&](int step_mistake, uint32_t shader_mistake) {
        MovingScene s = scene;
        std::vector<ModelDraw> d = draws;
        std::vector<uint32_t> words = packed.words;
        std::vector<glm::vec3> w;
        moving_step(s, 0.9, false, step_mistake);
        moving_draws(s, d, step_mistake);
        skin_on_cpu(jobs, rest, s.joints, words, w, false, shader_mistake);
        glm::dvec4 sum(0);          // of positions, normals, ways, boxes
        for (uint32_t i = 0; i < 6; ++i) {
            const ModelVertex v = vertex_unpack({words, packed.parts}, m.primitives[m.skinned[0].primitive], packed.parts[m.skinned[0].primitive], i);
            sum += glm::dvec4(glm::length(v.position), v.normal.x + 2 * v.normal.y + glm::dot(glm::vec3(v.tangent), glm::vec3(1, 2, 3)), glm::length(w[i]), 0);
        }
        sum.w = glm::length(d[scene.parts[0].draw].max);
        return sum;
    };
    const glm::dvec4 right = difference(0, 0);
    moving_step(scene, 0.1, false);
    const auto differs = [&](int a, uint32_t b, glm::bvec4 where) {
        const glm::dvec4 off = glm::abs(difference(a, b) - difference(0, 0));
        for (int i = 0; i < 4; ++i) CHECK((off[i] > 1e-3) == where[i]);
    };
    CHECK(right.z >= 0);
    differs(kBreakNoInverse, 0, {true, false, true, true});
    differs(0, 161, {false, true, false, false});
    differs(0, 162, {false, false, true, false});
    differs(kBreakBoxesAtRest, 0, {false, false, false, true});
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: test_skin <folder for temporary files>\n");
        return 2;
    }
    g_out = argv[1];
    fs::create_directories(g_out);
    test_weights();
    test_still();
    test_moving();
    test_like_rigid();
    test_mirrored();
    test_damaged();
    test_jobs();
    test_shader();
    std::printf("%s\n", g_failures == 0 ? "tests of skins passed" : "tests of skins FAILED");
    return g_failures == 0 ? 0 : 1;
}
