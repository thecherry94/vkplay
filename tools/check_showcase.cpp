// Checks the showcase scene (tools/make_showcase.cpp) without a GPU:
//   check_showcase <showcase.gltf> <poses.txt> [--catch leak|crack|inside_out|coplanar|texture]
// It loads without a warning; sizes and materials are sensible; the building
// is closed except for its two openings; nothing is inside out; no two
// surfaces lie in the same place; the camera poses are in free space.
// --catch damages the loaded scene first and succeeds only if that is noticed.
#include "base/camera.h"
#include "base/log.h"
#include "base/platform.h"
#include "mesh_builder.h"   // Rng
#include "ray_scene.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using glm::vec2, glm::vec3;

namespace {

int g_problems = 0;

template <typename... Args>
void problem(std::format_string<Args...> fmt, Args&&... args)
{
    if (++g_problems <= 40) log_error("{}", std::format(fmt, std::forward<Args>(args)...));
}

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

std::string node_of(const ModelData& m, const RayTriangle& t)
{
    const Primitive& p = m.primitives[m.instances[t.instance].primitive];
    return std::format("instance {} (material {})", t.instance, p.material);
}

// A ray from inside must end at something, on its front, or leave by an opening.
void check_ray(const RayScene& scene, vec3 o, vec3 d, size_t& leaks, size_t& backs)
{
    const RayHit hit = ray_nearest(scene, o, d, 0.0f, 1e9f);
    if (!hit.found) {
        if (!through_an_opening(o, d) && ++leaks <= 5) {
            problem("light leaks in: nothing from ({:.3f}, {:.3f}, {:.3f}) towards ({:.3f}, {:.3f}, {:.3f})", o.x, o.y, o.z, d.x, d.y, d.z);
        }
        return;
    }
    const ModelData& m = *scene.model;
    const RayTriangle& t = scene.triangles[hit.triangle];
    if (!hit.front && !m.materials[m.primitives[m.instances[t.instance].primitive].material].double_sided && ++backs <= 5) {
        const vec3 p = o + d * hit.t;
        problem("the back of a one-sided surface is visible at ({:.3f}, {:.3f}, {:.3f}), {}", p.x, p.y, p.z, node_of(m, t));
    }
}

void check_closed(const RayScene& scene)
{
    // Places in the air, away from furniture.
    const vec3 places[] = {{4.2f, 1.65f, 3.75f}, {-4.3f, 1.6f, -3.7f}, {0.3f, 1.5f, -0.9f}, {1.0f, 3.9f, 1.4f}, {-3.9f, 3.9f, 1.0f}, {4.4f, 3.7f, 3.4f},
                           {3.9f, 1.5f, -3.0f}, {0.6f, 2.9f, -3.0f}, {-3.8f, 0.6f, 0.6f}, {0.0f, 1.2f, 3.3f}, {4.3f, 4.1f, -0.9f}, {-4.4f, 3.0f, -2.0f}};
    size_t leaks = 0, backs = 0, rays = 0;
    Rng rng(3);
    for (const vec3& o : places) {
        for (int i = 0; i < 25000; ++i) {
            const float y = rng.in(-1, 1), a = rng.in(0, 6.2831853f), r = std::sqrt(std::max(1 - y * y, 0.0f));
            check_ray(scene, o, {r * std::cos(a), y, r * std::sin(a)}, leaks, backs);
            ++rays;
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
                if (glm::length(to) > 0.2f) check_ray(scene, o, glm::normalize(to), leaks, backs), ++rays;
            }
        }
    }
    log_info("{} rays from inside: {} leaks, {} backs", rays, leaks, backs);
}

void check_overlaps(const RayScene& scene)
{
    Rng rng(4);
    size_t found = 0;
    std::vector<RayHit> hits;
    for (uint32_t i = 0; i < scene.triangles.size(); ++i) {
        const RayTriangle& t = scene.triangles[i];
        const vec3 cross = glm::cross(t.e1, t.e2);
        if (glm::length(cross) < 1e-9f) continue;
        const vec3 n = glm::normalize(cross);
        for (int k = 0; k < 2; ++k) {
            // The middle, and a random point that keeps away from the edges.
            float u = rng.unit(), v = rng.unit();
            if (u + v > 1) u = 1 - u, v = 1 - v;
            u = 1.0f / 3 + (u - 1.0f / 3) * 0.9f * static_cast<float>(k), v = 1.0f / 3 + (v - 1.0f / 3) * 0.9f * static_cast<float>(k);
            const vec3 p = t.a + t.e1 * u + t.e2 * v;
            ray_all(scene, p - n * 1e-3f, n, 0.9e-3f, 1.1e-3f, hits);   // within 0.1 mm
            for (const RayHit& hit : hits) {
                if (hit.triangle == i) continue;
                const RayTriangle& other = scene.triangles[hit.triangle];
                const vec3 m = glm::cross(other.e1, other.e2);
                if (std::abs(glm::dot(glm::normalize(m), n)) < 0.9999f) continue;
                if (++found <= 5) problem("two surfaces in the same place at ({:.4f}, {:.4f}, {:.4f}): {} and {}", p.x, p.y, p.z, node_of(*scene.model, t), node_of(*scene.model, other));
            }
        }
    }
    log_info("{} places where surfaces coincide", found);
}

float to_linear(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }

void check_materials(const ModelData& model)
{
    for (size_t i = 0; i < model.textures.size(); ++i) {
        const TextureData& t = model.textures[i];
        if ((t.width & (t.width - 1)) != 0 || (t.height & (t.height - 1)) != 0) problem("texture {} is {} x {}", i, t.width, t.height);
    }
    for (size_t i = 0; i + 1 < model.materials.size(); ++i) {   // the last one is the loader's own
        const MaterialData& m = model.materials[i];
        vec3 mean = m.base_color, brightest = mean;
        if (m.tex_base_color >= 0) {
            const TextureData& t = model.textures[m.tex_base_color];
            vec3 sum(0), most(0);
            size_t count = 0;
            for (size_t p = 0; p < t.rgba.size(); p += 4 * 7) {
                if (m.alpha_mask && t.rgba[p + 3] < 128) continue;
                const vec3 c(to_linear(t.rgba[p] / 255.0f), to_linear(t.rgba[p + 1] / 255.0f), to_linear(t.rgba[p + 2] / 255.0f));
                sum += c, most = glm::max(most, c), ++count;
            }
            brightest *= most;
            mean *= sum / static_cast<float>(count);
        }
        const float low = std::max({mean.x, mean.y, mean.z}), high = std::max({brightest.x, brightest.y, brightest.z});
        if (low < 0.02f) problem("material {} reflects only {:.3f} of the light", i, low);
        if (high > (m.metallic > 0.5f ? 1.0f : 0.90f)) problem("material {} reflects {:.3f} of the light", i, high);
        const float glow = std::max({m.emissive.x, m.emissive.y, m.emissive.z});
        if (glow > 12.0f) problem("material {} glows with {:.1f}, the sun has 3", i, glow);
    }
}

void check_poses(const RayScene& scene, const std::filesystem::path& file)
{
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) {
        problem("cannot read {}", path_text(file));
        return;
    }
    std::istringstream text(std::string(bytes.begin(), bytes.end()));
    int count = 0;
    for (std::string line; std::getline(text, line);) {
        const size_t at = line.find("--camera ");
        if (line.starts_with("#") || at == std::string::npos) continue;
        std::string pose_text;
        std::istringstream(line.substr(at + 9)) >> pose_text;
        CameraPose pose;
        if (!parse_camera_pose(pose_text, pose)) {
            problem("not a camera pose: {}", line);
            continue;
        }
        ++count;
        const vec3 p = pose.position;
        if (p.x < kLeft || p.x > kRight || p.z < kBack || p.z > kFront || p.y < 0.1f || p.y > kCourtCeiling) problem("camera outside: {}", pose_text);
        float nearest = 1e9f;
        Rng rng(5);
        for (int i = 0; i < 3000; ++i) {
            const float y = rng.in(-1, 1), a = rng.in(0, 6.2831853f), r = std::sqrt(std::max(1 - y * y, 0.0f));
            const RayHit hit = ray_nearest(scene, p, {r * std::cos(a), y, r * std::sin(a)}, 0, 1e9f);
            if (hit.found) nearest = std::min(nearest, hit.t);
        }
        if (nearest < 0.15f) problem("camera {} is only {:.2f} m from something", pose_text, nearest);   // the near plane is at 0.1 m
    }
    if (count < 4) problem("only {} camera poses", count);
    log_info("{} camera poses", count);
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
    log_open(log_file);
    ModelData model;
    if (!model_load(argv[1], model)) return 1;
    std::vector<uint8_t> log_bytes;
    if (!read_file(log_file, log_bytes) || log_bytes.empty()) problem("the log cannot be read");
    if (std::string(log_bytes.begin(), log_bytes.end()).find("[warn]") != std::string::npos) problem("loading gave warnings");
    if (!catch_what.empty() && !damage(model, catch_what)) return 2;

    const RayScene scene = ray_scene_build(model);
    log_info("{} triangles in the scene, {} stored", scene.triangles.size(), model.indices.size() / 3);
    if (scene.triangles.size() > 600'000) problem("too many triangles");
    check_materials(model);
    check_closed(scene);
    check_overlaps(scene);
    check_poses(scene, argv[2]);

    if (!catch_what.empty()) {
        log_info("{}: {}", catch_what, g_problems ? "noticed" : "NOT NOTICED");
        return g_problems ? 0 : 1;
    }
    log_info("{} problems", g_problems);
    return g_problems ? 1 : 0;
}
