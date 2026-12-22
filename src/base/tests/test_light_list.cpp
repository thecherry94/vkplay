// The list of everything that glows (base/light_list.h), without a GPU. A GPU
// follows its numbers blindly, and a chance that is not what it claims to be
// makes a wrong picture that looks right.
#include "base/light_list.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <random>
#include <string>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                               \
        }                                                               \
    } while (0)

double area(const LightTriangle& l) { return 0.5 * glm::length(glm::cross(glm::dvec3(l.edge1), glm::dvec3(l.edge2))); }
double chance(const LightTriangle& l) { return l.density * area(l); }

// A square of 1 m, two triangles, with this material.
void add_square(ModelData& data, const MaterialData& material, const glm::mat4& world)
{
    if (data.vertices.empty()) {
        for (const glm::vec2 at : {glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(1, 1), glm::vec2(0, 1)}) {
            data.vertices.push_back({{at.x, at.y, 0}, at.x, {0, 0, 1}, at.y, {1, 0, 0, 1}});
        }
        data.indices = {0, 1, 2, 0, 2, 3};
    }
    data.primitives.push_back({0, 6, 0, 4, static_cast<uint32_t>(data.materials.size()), {0, 0, 0}, {1, 1, 0}});
    data.materials.push_back(material);
    data.instances.push_back({static_cast<uint32_t>(data.primitives.size() - 1), world});
}

glm::mat4 scaled(float x, float y, float z)
{
    glm::mat4 m(1.0f);
    m[0][0] = x;
    m[1][1] = y;
    m[2][2] = z;
    return m;
}

LightListData checked(const char* name, const ModelData& data)
{
    LightListData list = light_list_build(data);
    const std::string problem = light_list_problem(data, list);
    if (!problem.empty()) {
        std::printf("FAIL %s: %s\n", name, problem.c_str());
        ++g_failures;
    }
    return list;
}

MaterialData glowing(glm::vec3 light)
{
    MaterialData m;
    m.emissive = light;
    return m;
}

void check_sizes()
{
    ModelData data;
    add_square(data, glowing(glm::vec3(1)), glm::mat4(1.0f));
    add_square(data, MaterialData{}, glm::mat4(1.0f));                  // does not glow
    add_square(data, glowing(glm::vec3(1)), scaled(2, 3, 5));           // six times as large
    add_square(data, glowing(glm::vec3(1)), scaled(-2, 1, 1));          // mirrored
    MaterialData both = glowing(glm::vec3(4));
    both.double_sided = true;
    add_square(data, both, glm::mat4(1.0f));                            // four times as bright
    const LightListData list = checked("sizes", data);
    CHECK(list.lights.size() == 8);
    CHECK(list.first == (std::vector<uint32_t>{0, kNoLight, 2, 4, 6}));
    if (list.lights.size() != 8) return;
    const double all = 1 + 6 + 2 + 4;
    const double want[] = {1 / all, 6 / all, 2 / all, 4 / all};
    for (size_t i = 0; i < 8; ++i) CHECK(std::abs(chance(list.lights[i]) - want[i / 2] / 2) < 1e-6);
    CHECK(list.lights[0].flags == kLightOneSided);
    CHECK(list.lights[4].flags == (kLightOneSided | kLightMirrored));
    CHECK(list.lights[6].flags == 0);
    CHECK(list.lights[3].corner == glm::vec3(0) && list.lights[3].edge1 == glm::vec3(2, 3, 0) && list.lights[3].edge2 == glm::vec3(0, 3, 0));
}

// Left half black, right half white. A square that shows only the left half
// does not count, one that shows both counts half.
void check_textures()
{
    TextureData half = {.width = 256, .height = 256, .srgb = true};
    for (int i = 0; i < 256 * 256; ++i) {
        const uint8_t v = i % 256 < 128 ? 0 : 255;
        half.rgba.insert(half.rgba.end(), {v, v, v, 255});
    }
    for (const bool baked : {false, true}) {
        ModelData data;
        data.textures.push_back(half);
        if (baked) {
            data.textures[0].baked = texture_bake({half.rgba.data(), 256, 256}, true, {.uses = kUseColor}, {}, true);
            data.textures[0].rgba.clear();
        }
        MaterialData textured = glowing(glm::vec3(1));
        textured.tex_emissive = 0;
        add_square(data, textured, glm::mat4(1.0f));
        add_square(data, glowing(glm::vec3(1)), glm::mat4(1.0f));
        const LightListData list = checked("textures", data);
        CHECK(list.lights.size() == 4);
        if (list.lights.size() != 4) return;
        const double of_textured = chance(list.lights[0]) + chance(list.lights[1]);
        std::printf("a half white square, %s: chosen with chance %.4f, 0.3333 expected\n", baked ? "compressed" : "as in the file", of_textured);
        CHECK(std::abs(of_textured - 1.0 / 3) < 0.01);
        // The lower triangle (0 0, 1 0, 1 1) lies in the white half for three quarters.
        CHECK(std::abs(chance(list.lights[0]) / of_textured - 0.75) < 0.02);
        CHECK((list.lights[0].flags & kLightVaries) != 0);

        for (ModelVertex& v : data.vertices) v.u *= 0.45f;
        const LightListData dark = checked("dark half", data);
        CHECK(dark.lights.size() == 4 && dark.lights[0].density == 0 && dark.lights[1].density == 0);
    }
}

void check_nothing()
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    CHECK(checked("nothing at all", {}).lights.empty());
    ModelData dull;
    add_square(dull, MaterialData{}, glm::mat4(1.0f));
    CHECK(checked("nothing glows", dull).first.empty());
    for (const glm::vec3 light : {glm::vec3(nan), glm::vec3(inf), glm::vec3(1, -1, 1)}) {
        ModelData data;
        add_square(data, glowing(light), glm::mat4(1.0f));
        CHECK(checked("no plain light", data).lights.empty());
    }
    ModelData flat;
    add_square(flat, glowing(glm::vec3(1)), scaled(1, 0, 1));
    CHECK(checked("no size", flat).lights.empty());

    ModelData absurd;                      // a float cannot hold its chance per square metre
    add_square(absurd, glowing(glm::vec3(1)), scaled(1e30f, 1e30f, 1));
    CHECK(checked("larger than the universe", absurd).lights.empty());

    // Among good ones they keep their place and are never chosen.
    ModelData mixed;
    add_square(mixed, glowing(glm::vec3(1)), scaled(1, 0, 1));
    add_square(mixed, glowing(glm::vec3(1)), scaled(nan, 1, 1));
    add_square(mixed, glowing(glm::vec3(1e-30f)), scaled(1e-3f, 1e-3f, 1));
    add_square(mixed, glowing(glm::vec3(1)), glm::mat4(1.0f));
    const LightListData list = checked("mixed", mixed);
    CHECK(list.lights.size() == 8);
    for (size_t i = 0; i < std::min<size_t>(list.lights.size(), 4); ++i) CHECK(list.lights[i].density == 0);
}

void check_many()
{
    std::mt19937 random(3);
    std::uniform_real_distribution<float> size(-6, 1);
    ModelData data;
    add_square(data, glowing(glm::vec3(1)), glm::mat4(1.0f));
    data.instances.clear();
    for (uint64_t i = 0; i < kMaxLights / 2; ++i) data.instances.push_back({0, scaled(std::exp(size(random)), std::exp(size(random)), 1)});
    const LightListData list = checked("very many", data);
    CHECK(list.lights.size() == kMaxLights);
    double sum = 0;
    for (const LightTriangle& l : list.lights) sum += chance(l);
    std::printf("%zu lights: all chances together %.7f\n", list.lights.size(), sum);
    data.instances.push_back({0, glm::mat4(1.0f)});
    CHECK(checked("too many", data).lights.empty());
}

// What must never reach a GPU is noticed.
void check_damage()
{
    ModelData data;
    for (int i = 1; i < 5; ++i) add_square(data, glowing(glm::vec3(static_cast<float>(i * i))), glm::mat4(1.0f));
    const LightListData good = checked("before the damage", data);
    const std::pair<const char*, std::function<void(LightListData&)>> damages[] = {
        {"slot leads out", [](LightListData& l) { l.table[2].other = 8; }},
        {"no share", [](LightListData& l) { l.table[2].own = std::numeric_limits<float>::quiet_NaN(); }},
        {"share above 1", [](LightListData& l) { l.table[2].own = 1.5f; }},
        {"wrong share", [](LightListData& l) { l.table[0].own *= 0.9f; }},
        {"wrong density", [](LightListData& l) { l.lights[3].density *= 1.1f; }},
        {"density not a number", [](LightListData& l) { l.lights[3].density = std::numeric_limits<float>::quiet_NaN(); }},
        {"instance out of range", [](LightListData& l) { l.lights[7].instance = 4; }},
        {"triangle out of range", [](LightListData& l) { l.lights[7].triangle = 2; }},
        {"first out of range", [](LightListData& l) { l.first[3] = 7; }},
        {"instance forgotten", [](LightListData& l) { l.first[3] = kNoLight; }},
        {"table too short", [](LightListData& l) { l.table.pop_back(); }},
        {"first too short", [](LightListData& l) { l.first.pop_back(); }},
        {"tables without lights", [](LightListData& l) { l.lights.clear(); }},
    };
    for (const auto& [name, damage] : damages) {
        LightListData list = good;
        damage(list);
        if (!light_list_problem(data, list).empty()) continue;
        std::printf("FAIL not noticed: %s\n", name);
        ++g_failures;
    }
}

// The list stays as it is made, so what can move must not be in it. Then a
// path that hits such a lamp by chance counts all of its light (light_claim).
void check_moving(const std::string& models)
{
    ModelData data;
    CHECK(model_load(models + "/moving_lamps.gltf", data));
    CHECK(data.moving_instances == 1);
    const LightListData list = checked("two lamps, one moves", data);
    CHECK(list.lights.size() == 12);                    // the still one: a box
    CHECK(list.first.size() == data.instances.size() && list.first.back() == kNoLight);
    for (const LightTriangle& l : list.lights) CHECK(l.instance + data.moving_instances < data.instances.size());

    CHECK(light_list_leaves_out(data));
    data.moving_instances = 0;
    CHECK(!light_list_leaves_out(data));
    data.moving_instances = 1;

    CHECK(light_list_build(data, true).lights.size() == 24);    // mistake 109

    ModelData only;
    CHECK(model_load(models + "/moving_scene.gltf", only));
    CHECK(checked("the only lamp moves", only).lights.empty());
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    check_sizes();
    check_textures();
    check_nothing();
    check_many();
    check_damage();
    check_moving(argv[1]);
    for (const char* file : {"/showcase/showcase.gltf", "/test_scene.gltf", "/reference/panel.gltf", "/reference/lamps.gltf"}) {
        ModelData data;
        CHECK(model_load(std::string(argv[1]) + file, data));
        const LightListData list = checked(file, data);
        CHECK(!list.lights.empty());
        std::printf("%s: %zu lights\n", file, list.lights.size());
    }
    if (g_failures == 0) std::printf("all light list tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
