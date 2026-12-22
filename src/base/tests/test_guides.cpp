// The guide images' maths (shaders/guides_core.slang), translated to C++ and
// run without a GPU. The specular albedo is compared with the light that the
// material of pbr.slang really mirrors.
#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

struct CpuGroups {   // what slangc generates for an entry point
    uint32_t first[3], end[3];
};
extern "C" void guides_of_surfaces(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

// Must match test_guides_probe.slang.
struct Query {
    glm::vec4 base_metal, v_roughness;
    glm::vec4 normal = {0, 0, 1, 0}, geometric = {0, 0, 1, 0}, emission = {};
};
struct Answer {
    glm::vec4 diffuse, specular, normal_roughness, mirrored, direction;
    glm::vec4 sky_diffuse, sky_specular, sky_normal_roughness;
};

int g_failures = 0;
void expect(bool ok, const char* what)
{
    if (!ok && g_failures++ < 20) std::printf("FAIL %s\n", what);
}

std::vector<Answer> ask(const std::vector<Query>& queries, uint32_t samples)
{
    std::vector<Answer> answers(queries.size());
    struct {
        const Query* queries;
        Answer* answers;
        uint32_t count, samples;
    } push = {queries.data(), answers.data(), static_cast<uint32_t>(queries.size()), samples};
    void* globals[] = {&push};
    CpuGroups groups = {{0, 0, 0}, {push.count, 1, 1}};
    guides_of_surfaces(&groups, nullptr, globals);
    return answers;
}

glm::vec3 at_cosine(float c)
{
    return {std::sqrt(1.0f - c * c), 0.0f, c};
}

bool same(glm::vec3 a, glm::vec3 b, float tolerance = 1e-5f)
{
    return glm::length(a - b) < tolerance;
}

void specular_albedo()
{
    const struct {
        const char* name;
        glm::vec4 base_metal;
    } materials[] = {
        {"non-metal", {0.8f, 0.8f, 0.8f, 0.0f}},
        {"gold", {1.0f, 0.77f, 0.34f, 1.0f}},
        {"blue metal", {0.0f, 0.0f, 1.0f, 1.0f}},
        {"white metal", {1.0f, 1.0f, 1.0f, 1.0f}},
    };
    // The formula is a fit, and at the edge of a very rough metal it is up to
    // 0.2 too dark. It is the one the guide prescribes, so it stays; the limits
    // here are what it can do.
    std::printf("specular albedo against sampling the material: largest difference by roughness, and for cosines from 0.3 on\n");
    for (const auto& m : materials) {
        std::printf("  %-12s", m.name);
        for (float roughness : {0.1f, 0.25f, 0.5f, 0.75f, 1.0f}) {
            std::vector<Query> queries;
            for (int i = 1; i <= 10; ++i) queries.push_back({m.base_metal, glm::vec4(at_cosine(0.1f * static_cast<float>(i)), roughness)});
            const std::vector<Answer> answers = ask(queries, 4000);
            float worst = 0.0f, worst_not_grazing = 0.0f;
            for (size_t i = 0; i < answers.size(); ++i) {
                const glm::vec3 d = glm::abs(glm::vec3(answers[i].specular) - glm::vec3(answers[i].mirrored));
                const float most = std::max({d.x, d.y, d.z});
                worst = std::max(worst, most);
                if (i >= 2) worst_not_grazing = std::max(worst_not_grazing, most);
            }
            std::printf("  %.2f: %.3f %.3f", roughness, worst, worst_not_grazing);
            expect(worst < (roughness > 0.5f ? 0.22f : 0.06f) && worst_not_grazing < 0.11f,
                   "specular albedo is the light the material mirrors");
        }
        std::printf("\n");
    }
}

void other_guides()
{
    const glm::vec4 view(at_cosine(0.8f), 0.4f);
    const std::vector<Answer> a = ask(
        {
            {{0.6f, 0.3f, 0.1f, 0.0f}, view},                                                       // 0 paint
            {{0.6f, 0.3f, 0.1f, 1.0f}, view},                                                       // 1 metal
            {{0.0f, 0.0f, 0.0f, 1.0f}, view},                                                       // 2 black metal
            {{0.0f, 0.0f, 0.0f, 0.0f}, view, {0, 0, 1, 0}, {0, 0, 1, 0}, {30.0f, 3.0f, 0.0f, 0}},   // 3 a red sign
            {{0.6f, 0.3f, 0.1f, 0.0f}, view, {0, 0, 1, 0}, {0, 0, 1, 0}, {0.01f, 0.01f, 0.01f, 0}}, // 4 hardly glowing
            // 5: seen at a flat angle, and the normal map leans away from the viewer
            {{0.6f, 0.3f, 0.1f, 0.0f}, glm::vec4(at_cosine(0.05f), 0.4f), glm::vec4(-at_cosine(0.95f).x, 0, at_cosine(0.95f).z, 0)},
        },
        1);
    expect(same(a[0].diffuse, {0.6f, 0.3f, 0.1f}), "diffuse albedo of paint is its colour, linear");
    expect(glm::vec3(a[1].diffuse).x <= 1e-4f, "a metal has no diffuse albedo");
    expect(a[2].diffuse.x + a[2].specular.x >= 1e-4f && a[2].diffuse.x > 0, "never black in both");
    expect(same(a[3].diffuse, glm::vec3(30, 3, 0) / 31.0f, 2e-4f), "a glowing surface shows its glow, 0 to 1");
    expect(same(a[4].diffuse, {0.6f, 0.3f, 0.1f}), "a faint glow changes nothing");
    expect(a[0].normal_roughness == glm::vec4(0, 0, 1, 0.4f), "normal unpacked, roughness not squared");
    expect(same(a[0].direction, at_cosine(0.8f) * glm::vec3(-1, 0, 1)), "the mirror direction");
    expect(a[5].direction.z > 0 && same(a[5].direction, at_cosine(0.05f) * glm::vec3(-1, 0, 1)),
           "never into the surface: the triangle is the mirror then");
    expect(same(a[0].sky_diffuse, glm::vec3(0.5f)) && same(a[0].sky_specular, glm::vec3(0)) &&
               a[0].sky_normal_roughness == glm::vec4(0),
           "sky: the values the guide names");
}

}   // namespace

int main()
{
    specular_albedo();
    other_guides();
    if (g_failures == 0) std::printf("all guide tests passed (on the CPU)\n");
    return g_failures == 0 ? 0 : 1;
}
