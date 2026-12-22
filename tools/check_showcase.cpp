// Checks the showcase scene (tools/make_showcase.cpp) without a GPU:
//   check_showcase <showcase.gltf> <poses.txt> [--catch leak|crack|inside_out|coplanar|texture]
// It loads without a warning; sizes and materials are sensible; the building
// is closed except for its two openings; nothing is inside out; no two
// surfaces lie in the same place; the camera poses are in free space.
// --catch damages the loaded scene first and succeeds only if that is noticed.
#include "scene_checks.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>

using glm::vec2, glm::vec3;

namespace {

// The building as the generator describes it.
constexpr float kLeft = -4.8f, kRight = 4.8f, kFront = 4.2f, kBack = -4.4f, kArcadeBack = -1.65f, kArcadeFront = -1.15f;
constexpr float kCourtCeiling = 4.40f, kGalleryCeiling = 3.32f;

// Whether a ray that left the building went through the roof's opening or the window.
bool through_an_opening(vec3 o, vec3 d)
{
    if (d.y > 0) {
        const vec3 p = o + d * ((4.60f - o.y) / d.y);
        if (p.x > -2.40f && p.x < 3.90f && p.z > -0.70f && p.z < 3.50f) return true;
    }
    if (d.x > 0) {
        const vec3 p = o + d * ((kRight + 0.20f - o.x) / d.x);
        if (p.z > 0.25f && p.z < 2.55f && p.y > 1.23f && p.y < 3.05f) return true;
    }
    return false;
}

void check_closed(const RayScene& scene)
{
    // Places in the air, away from furniture.
    const vec3 places[] = {{4.2f, 1.65f, 3.75f}, {-4.3f, 1.6f, -3.7f}, {0.3f, 1.5f, -0.9f}, {1.0f, 3.9f, 1.4f}, {-3.9f, 3.9f, 1.0f}, {4.4f, 3.7f, 3.4f},
                           {3.9f, 1.5f, -3.0f}, {0.6f, 2.9f, -3.0f}, {-3.8f, 0.6f, 0.6f}, {0.0f, 1.2f, 3.3f}, {4.3f, 4.1f, -0.9f}, {-4.4f, 3.0f, -2.0f}};
    RayCount count;
    Rng rng(3);
    for (const vec3& o : places) {
        for (int i = 0; i < 25000; ++i) {
            check_ray(scene, through_an_opening, o, random_direction(rng), count);
        }
    }
    // Cracks are thin, and they are where bodies meet: aim there.
    const float x[2] = {kLeft, kRight}, z[2] = {kFront, kBack};
    std::vector<std::pair<vec3, vec3>> seams;
    for (float sx : x) {
        seams.push_back({{sx, 0, kFront}, {sx, kCourtCeiling, kFront}});
        seams.push_back({{sx, 0, kBack}, {sx, kGalleryCeiling, kBack}});
        seams.push_back({{sx, 0, kArcadeFront}, {sx, kCourtCeiling, kArcadeFront}});
        seams.push_back({{sx, 0, kArcadeBack}, {sx, kGalleryCeiling, kArcadeBack}});
        seams.push_back({{sx, 0, kArcadeFront}, {sx, 0, kFront}});
        seams.push_back({{sx, kCourtCeiling, kArcadeFront}, {sx, kCourtCeiling, kFront}});
        seams.push_back({{sx, 0, kBack}, {sx, 0, kArcadeBack}});
        seams.push_back({{sx, kGalleryCeiling, kBack}, {sx, kGalleryCeiling, kArcadeBack}});
    }
    for (float sz : z) seams.push_back({{kLeft, 0, sz}, {kRight, 0, sz}});
    seams.push_back({{kLeft, kCourtCeiling, kFront}, {kRight, kCourtCeiling, kFront}});
    seams.push_back({{kLeft, kGalleryCeiling, kBack}, {kRight, kGalleryCeiling, kBack}});
    for (float sz : {kArcadeFront, kArcadeBack}) seams.push_back({{kLeft, sz == kArcadeFront ? kCourtCeiling : kGalleryCeiling, sz}, {kRight, sz == kArcadeFront ? kCourtCeiling : kGalleryCeiling, sz}});
    for (const auto& [a, b] : seams) {
        for (const vec3& o : places) {
            for (int i = 0; i < 400; ++i) {
                const vec3 jitter(rng.in(-0.05f, 0.05f), rng.in(-0.05f, 0.05f), rng.in(-0.05f, 0.05f));
                const vec3 to = glm::mix(a, b, rng.unit()) + jitter - o;
                if (glm::length(to) > 0.2f) check_ray(scene, through_an_opening, o, glm::normalize(to), count);
            }
        }
    }
    log_info("{} rays from inside: {} leaks, {} backs", count.rays, count.leaks, count.backs);
}

// Damage for --catch.
bool damage(ModelData& m, const std::string& what)
{
    if (what == "leak") {   // the largest flat body: a wall or the ground is gone
        const auto size = [&](const Instance& i) { return glm::length(m.primitives[i.primitive].max - m.primitives[i.primitive].min); };
        m.instances.erase(std::max_element(m.instances.begin(), m.instances.end(), [&](const Instance& a, const Instance& b) { return size(a) < size(b); }));
    } else if (what == "crack") {   // the back wall 35 cm further back, a slit of 5 cm at its ends
        for (Instance& i : m.instances) {
            const Primitive& p = m.primitives[i.primitive];
            if ((vec3(i.world * glm::vec4((p.min + p.max) * 0.5f, 1))).z < -4.5f) i.world[3].z -= 0.35f;
        }
    } else if (what == "inside_out") {
        Primitive& p = m.primitives[m.instances[0].primitive];
        for (uint32_t i = p.first_index; i < p.first_index + p.index_count; i += 3) std::swap(m.indices[i + 1], m.indices[i + 2]);
    } else if (what == "coplanar") {
        m.instances.push_back(m.instances[0]);
    } else if (what == "texture") {
        m.textures[0].width -= 1;
    } else {
        return false;
    }
    return true;
}

}   // namespace

int main(int argc, char** argv)
{
    const std::string catch_what = argc == 5 && std::string(argv[3]) == "--catch" ? argv[4] : "";
    if (argc != 3 && catch_what.empty()) {
        log_error("usage: check_showcase <showcase.gltf> <poses.txt> [--catch leak|crack|inside_out|coplanar|texture]");
        return 2;
    }
    const std::filesystem::path log_file = "show_check" + (catch_what.empty() ? "" : "_" + catch_what) + ".log";
    ModelData model;
    if (!load_quietly(argv[1], log_file, model)) return 1;
    if (!catch_what.empty() && !damage(model, catch_what)) return 2;

    const RayScene scene = ray_scene_build(model);
    const SceneLimits limits = {{kLeft, 0.1f, kBack}, {kRight, kCourtCeiling, kFront}, 600'000, 12.0f, 20'000};
    check_size(scene, limits);
    check_materials(model, limits.glow);
    check_closed(scene);
    check_overlaps(scene);
    check_poses(scene, argv[2], limits);

    if (!catch_what.empty()) {
        log_info("{}: {}", catch_what, problems() ? "noticed" : "NOT NOTICED");
        return problems() ? 0 : 1;
    }
    log_info("{} problems", problems());
    return problems() ? 1 : 0;
}
