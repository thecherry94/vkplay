// Shows a glTF file without a GPU: a small path tracer for looking at a
// scene while building it. It imitates the renderer's sun, sky and material
// roughly; the renderer's own reference picture is another program's job.
//   preview_model <model.gltf|world.txt> <out.png> <x,y,z,yaw,pitch> [name=value ...]
//       [environment=<file.hdr>]
// name: view (0 lit, 1 base colour, 2 normals, 3 depth, 4 base colour with
//       sun and shadow, 5 geometric normals), width, height, samples, bounces, threads, exposure,
//       sun_azimuth, sun_elevation, sun_strength, sun_size, sky (strength of the
//       computed sky or the photograph), tonemapper (0 neutral, 1 ACES), aux (1: also writes
//       <out>.light.pfm, .albedo.pfm and .normal.pfm, the light and guides for a denoiser),
//       time (seconds into the file's animations), people (1: with those of people.txt beside it), fov (vertical, in degrees; 60)
#include "base/camera.h"
#include "base/environment.h"
#include "base/image_io.h"
#include "base/log.h"
#include "base/people.h"
#include "base/pfm.h"
#include "base/world_file.h"
#include "ray_scene.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <thread>

namespace {

constexpr float kPi = 3.14159265f;

struct Random {
    uint64_t state;
    float next()   // PCG32, 0 <= x < 1
    {
        const uint64_t old = state;
        state = old * 6364136223846793005ull + 1442695040888963407ull;
        const uint32_t x = static_cast<uint32_t>(((old >> 18) ^ old) >> 27), r = static_cast<uint32_t>(old >> 59);
        return static_cast<float>(((x >> r) | (x << ((32 - r) & 31))) >> 8) / 16777216.0f;
    }
};

float to_linear(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }
float to_srgb(float c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f; }
glm::vec3 to_linear(glm::vec3 c) { return {to_linear(c.x), to_linear(c.y), to_linear(c.z)}; }

// As shaders/sky.slang with blur 0.
glm::vec3 sky(glm::vec3 d)
{
    const glm::vec3 zenith(0.22f, 0.42f, 0.85f), horizon(0.80f, 0.88f, 1.00f), ground(0.22f, 0.20f, 0.17f);
    const glm::vec3 above = glm::mix(horizon, zenith, std::sqrt(glm::clamp(d.y, 0.0f, 1.0f)));
    return glm::mix(ground, above, glm::smoothstep(-0.02f, 0.02f, d.y));
}

// As environment_light in shaders/environment.slang.
glm::vec3 photograph(const EnvironmentData& e, glm::vec3 d)
{
    const int width = static_cast<int>(e.size.x), height = static_cast<int>(e.size.y);
    const float u = (0.5f + std::atan2(d.x, -d.z) / (2 * kPi)) * static_cast<float>(width) - 0.5f;
    const float v = std::acos(glm::clamp(d.y, -1.0f, 1.0f)) / kPi * static_cast<float>(height) - 0.5f;
    const float x = std::floor(u), y = std::floor(v);
    const auto texel = [&](int i, int j) {
        return glm::vec3(e.texels[static_cast<size_t>(std::clamp(j, 0, height - 1)) * width + (i + width) % width]);
    };
    const int i = static_cast<int>(x), j = static_cast<int>(y);
    return glm::mix(glm::mix(texel(i, j), texel(i + 1, j), u - x), glm::mix(texel(i, j + 1), texel(i + 1, j + 1), u - x), v - y);
}

struct Point {
    glm::vec3 position, normal, geometric, base_color, emissive;
    float metallic, roughness;
};

// Everything about the surface that was hit, turned towards the viewer.
Point describe(const RayScene& scene, const RayHit& hit, glm::vec3 origin, glm::vec3 direction)
{
    const ModelData& m = *scene.model;
    const RayTriangle t = ray_triangle(scene, hit);
    const Instance& instance = m.instances[t.instance];
    const Primitive& part = m.primitives[instance.primitive];
    const MaterialData& material = m.materials[part.material];
    ModelVertex v[3];
    for (int i = 0; i < 3; ++i) v[i] = m.vertices[part.first_vertex + m.indices[t.first_index + i]];
    const float w[3] = {1.0f - hit.u - hit.v, hit.u, hit.v};
    glm::vec3 n(0.0f);
    glm::vec4 tangent(0.0f);
    float tu = 0, tv = 0;
    for (int i = 0; i < 3; ++i) {
        n += v[i].normal * w[i];
        tangent += v[i].tangent * w[i];
        tu += v[i].u * w[i];
        tv += v[i].v * w[i];
    }
    const glm::mat3 world(instance.world);
    n = glm::normalize(glm::transpose(glm::inverse(world)) * n);
    const auto value = [&](int texture) {
        return texture < 0 ? glm::vec4(1.0f) : sample_texture(m.textures[texture], tu, tv);
    };
    Point p;
    p.position = origin + direction * hit.t;
    p.geometric = glm::normalize(glm::cross(t.e1, t.e2));
    if (glm::dot(p.geometric, direction) > 0) p.geometric = -p.geometric;
    if (material.tex_normal >= 0) {
        const glm::vec3 s = glm::vec3(value(material.tex_normal)) * 2.0f - 1.0f;
        glm::vec3 along = world * glm::vec3(tangent);
        along = glm::normalize(along - n * glm::dot(n, along));
        const glm::vec3 across = glm::cross(n, along) * (v[0].tangent.w * glm::determinant(world) < 0 ? -1.0f : 1.0f);   // mirrored too
        const float k = material.normal_scale;
        n = glm::normalize(along * (s.x * k) + across * (s.y * k) + n * s.z);
    }
    if (glm::dot(n, p.geometric) < 0) n = -n;
    if (glm::dot(n, direction) > -1e-3f) n = glm::normalize(n - direction * (glm::dot(n, direction) + 1e-3f));
    p.normal = n;
    p.base_color = glm::vec3(material.base_color) * to_linear(glm::vec3(value(material.tex_base_color)));
    const glm::vec4 mr = value(material.tex_metal_rough);
    p.roughness = std::max(material.roughness * mr.g, 0.045f);
    p.metallic = material.metallic * mr.b;
    p.emissive = material.emissive * to_linear(glm::vec3(value(material.tex_emissive)));
    return p;
}

glm::vec3 fresnel(glm::vec3 f0, float c)
{
    return f0 + (1.0f - f0) * std::pow(1.0f - glm::clamp(c, 0.0f, 1.0f), 5.0f);
}
float smith_g1(float c, float a2) { return 2.0f * c / (c + std::sqrt(a2 + (1 - a2) * c * c)); }

glm::vec3 brdf(const Point& p, glm::vec3 v, glm::vec3 l)
{
    const glm::vec3 h = glm::normalize(v + l), f0 = glm::mix(glm::vec3(0.04f), p.base_color, p.metallic);
    const float nl = glm::dot(p.normal, l), nv = glm::dot(p.normal, v), nh = glm::dot(p.normal, h);
    const float a = p.roughness * p.roughness, a2 = a * a, k = nh * nh * (a2 - 1) + 1;
    const float d = a2 / (kPi * k * k);
    const glm::vec3 f = fresnel(f0, glm::dot(v, h));
    return f * (d * smith_g1(nl, a2) * smith_g1(nv, a2) / (4 * nl * nv)) +
           p.base_color * ((1 - p.metallic) / kPi * (1 - fresnel(glm::vec3(0.04f), nv).x));
}

glm::mat3 frame_around(glm::vec3 n)
{
    const glm::vec3 a = glm::normalize(glm::cross(n, std::abs(n.x) < 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0)));
    return {a, glm::cross(n, a), n};
}

// Glowing triangles, to aim rays at: chosen by how much light they send out.
struct Lights {
    std::vector<uint32_t> triangles;
    std::vector<float> until;   // running sum of their power
};

struct Settings {
    Lights lights;
    glm::vec3 to_sun, sun;
    float sun_radius;
    int bounces, view;
    float sky_strength;
    const EnvironmentData* photograph;   // null: the computed sky
};

struct Guides {
    glm::vec3 albedo = glm::vec3(0), normal = glm::vec3(0);   // of the first surface
};

float offset_at(const Point& p) { return 2e-4f + 1e-6f * glm::length(p.position); }

Lights find_lights(const RayScene& scene)
{
    Lights lights;
    const ModelData& m = *scene.model;
    std::vector<float> mean;   // of each material's emissive picture
    for (const MaterialData& material : m.materials) {
        glm::vec3 sum(1.0f);
        if (material.tex_emissive >= 0) {
            sum = glm::vec3(0.0f);
            for (int i = 0; i < 1024; ++i) {
                sum += to_linear(glm::vec3(sample_texture(m.textures[material.tex_emissive], static_cast<float>(i % 32) / 32, static_cast<float>(i / 32) / 32))) / 1024.0f;
            }
        }
        mean.push_back(glm::dot(sum * material.emissive, glm::vec3(1.0f / 3)));
    }
    float total = 0;
    for (uint32_t i = 0; i < scene.triangles.size(); ++i) {
        const RayTriangle& t = scene.triangles[i];
        const float power = mean[m.primitives[m.instances[t.instance].primitive].material] * glm::length(glm::cross(t.e1, t.e2)) * 0.5f;
        if (!(power > 0)) continue;
        total += power;
        lights.triangles.push_back(i);
        lights.until.push_back(total);
    }
    return lights;
}

glm::vec3 trace(const RayScene& scene, const Settings& s, glm::vec3 o, glm::vec3 d, Random& random, Guides& guides)
{
    glm::vec3 sum(0.0f), weight(1.0f);
    bool aimed = false;   // the light found by this ray was already added by aiming at it
    for (int bounce = 0;; ++bounce) {
        const RayHit hit = ray_nearest(scene, o, d, 0.0f, 1e9f, true);
        glm::vec3 light(0.0f);
        if (!hit.found) {
            light = (s.photograph ? photograph(*s.photograph, d) : sky(d)) * s.sky_strength;
        }
        Point p = {};
        if (hit.found) {
            p = describe(scene, hit, o, d);
            light = aimed ? glm::vec3(0.0f) : p.emissive;
            if (bounce == 0) guides = {glm::min(p.base_color + p.emissive, glm::vec3(1.0f)), p.normal};
        }
        if (s.view == 1) return p.base_color;
        if (s.view == 2) return hit.found ? p.normal * 0.5f + 0.5f : glm::vec3(0);
        if (s.view == 3) return glm::vec3(hit.found ? 1.0f / (1.0f + hit.t * 0.35f) : 0.0f);
        if (s.view == 5) return hit.found ? p.geometric * 0.5f + 0.5f : glm::vec3(0);
        // Rare very bright paths would leave specks; previews may be a little too dark.
        sum += bounce == 0 ? light : weight * glm::min(light, glm::vec3(8.0f));
        if (!hit.found || bounce >= s.bounces) return sum;

        const glm::vec3 v = -d;
        o = p.position + p.geometric * offset_at(p);
        glm::vec3 l = s.to_sun;
        if (s.sun_radius > 0) {
            const float r = s.sun_radius * std::sqrt(random.next()), phi = 2 * kPi * random.next();
            const glm::mat3 f = frame_around(s.to_sun);
            l = glm::normalize(l + r * (std::cos(phi) * f[0] + std::sin(phi) * f[1]));
        }
        const float nl = glm::dot(p.normal, l);
        if (nl > 0 && glm::dot(p.geometric, l) > 0 && !ray_is_blocked(scene, o, l, 0.0f, 1e9f)) {
            glm::vec3 c = brdf(p, v, l) * s.sun * nl;
            if (bounce > 0) c = glm::min(c, glm::vec3(8.0f));
            sum += weight * c;
        }
        const bool shiny = p.roughness < 0.3f;   // then the mirror-like part waits for a ray to hit
        if (s.view == 0 && !s.lights.triangles.empty()) {
            // Of several points on lamps the one that promises most, then one ray (as shaders/lights.slang).
            constexpr int candidates = 8;
            float total = 0, promise = 0;
            glm::vec3 kept(0.0f), kept_dir(0.0f);
            float kept_distance = 0;
            for (int k = 0; k < candidates; ++k) {
                const float pick = random.next() * s.lights.until.back();
                const size_t i = std::min<size_t>(std::upper_bound(s.lights.until.begin(), s.lights.until.end(), pick) - s.lights.until.begin(), s.lights.until.size() - 1);
                const RayTriangle& t = scene.triangles[s.lights.triangles[i]];
                RayHit at;
                at.triangle = s.lights.triangles[i];
                const float r = std::sqrt(random.next());
                at.v = r * random.next(), at.u = r - at.v;
                const glm::vec3 to = t.a + t.e1 * at.u + t.e2 * at.v - o, area = glm::cross(t.e1, t.e2) * 0.5f;
                const float far_away = glm::length(to), choice = random.next();
                const glm::vec3 dir = to / far_away;
                const float nl2 = glm::dot(p.normal, dir), facing = -glm::dot(area, dir);   // cosine times area
                if (!(nl2 > 0 && facing > 0 && glm::dot(p.geometric, dir) > 0)) continue;
                at.t = far_away;
                const glm::vec3 glow = describe(scene, at, o, dir).emissive;
                const float chance = (s.lights.until[i] - (i ? s.lights.until[i - 1] : 0.0f)) / s.lights.until.back();
                const glm::vec3 reflected = shiny ? p.base_color * ((1 - p.metallic) / kPi) : brdf(p, v, dir);
                const glm::vec3 brings = reflected * glow * (nl2 * facing / (std::max(far_away * far_away, 1e-3f) * chance));
                const float w = brings.x + brings.y + brings.z;
                if (!(w > 0)) continue;
                total += w;
                if (choice * total < w) kept = brings, kept_dir = dir, kept_distance = far_away, promise = w;
            }
            if (promise > 0 && !ray_is_blocked(scene, o, kept_dir, 0.0f, kept_distance * 0.9995f - 1e-4f)) {
                sum += weight * glm::min(kept * (total / (candidates * promise)), glm::vec3(8.0f));
            }
        }
        if (s.view == 4) return sum + p.base_color * 0.35f * (0.6f + 0.4f * p.normal.y);

        const glm::vec3 f0 = glm::mix(glm::vec3(0.04f), p.base_color, p.metallic);
        const glm::vec3 f = fresnel(f0, glm::dot(p.normal, v));
        const float shine = std::max(f.x, std::max(f.y, f.z));
        const float matte = (1 - p.metallic) * std::max(p.base_color.x, std::max(p.base_color.y, p.base_color.z));
        const float choose = glm::clamp(shine / (shine + matte + 1e-6f), 0.1f, p.metallic > 0.99f ? 1.0f : 0.9f);
        const float u1 = random.next(), u2 = random.next(), phi = 2 * kPi * u2;
        const glm::mat3 around = frame_around(p.normal);
        aimed = true;
        if (random.next() < choose) {
            aimed = !shiny;
            const float a = p.roughness * p.roughness;
            const float c = std::sqrt((1 - u1) / (1 + (a * a - 1) * u1)), si = std::sqrt(std::max(1 - c * c, 0.0f));
            const glm::vec3 h = around * glm::vec3(si * std::cos(phi), si * std::sin(phi), c);
            d = glm::reflect(-v, h);
            const float vh = glm::dot(v, h), out = glm::dot(p.normal, d), nv = glm::dot(p.normal, v);
            if (vh <= 0 || out <= 0 || glm::dot(p.geometric, d) <= 0) return sum;
            const float g = smith_g1(out, a * a) * smith_g1(nv, a * a);
            weight *= fresnel(f0, vh) * std::min(g * vh / (nv * c), 4.0f) / choose;
        } else {
            const float r = std::sqrt(u1);
            d = around * glm::vec3(r * std::cos(phi), r * std::sin(phi), std::sqrt(1 - u1));
            if (glm::dot(p.geometric, d) <= 0) return sum;
            weight *= p.base_color * ((1 - p.metallic) * (1 - fresnel(glm::vec3(0.04f), glm::dot(p.normal, v)).x) / (1 - choose));
        }
        if (bounce >= 2) {
            const float keep = std::min(std::max(weight.x, std::max(weight.y, weight.z)), 0.95f);
            if (random.next() >= keep) return sum;
            weight /= keep;
        }
    }
}

// As shaders/tonemap.slang, "neutral".
glm::vec3 tone_map(glm::vec3 c)
{
    const float start = 0.76f, x = std::min(c.x, std::min(c.y, c.z));
    c -= x < 0.08f ? x - 6.25f * x * x : 0.04f;
    const float peak = std::max(c.x, std::max(c.y, c.z));
    if (peak < start) return c;
    const float d = 1 - start, new_peak = 1 - d * d / (peak + d - start);
    c *= new_peak / peak;
    return glm::mix(c, glm::vec3(new_peak), 1 - 1 / (0.15f * (peak - new_peak) + 1));
}

glm::vec3 aces(glm::vec3 x)
{
    x = glm::min(x, glm::vec3(1000.0f));
    return (x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f);
}

}   // namespace

int main(int argc, char** argv)
{
    CameraPose pose;
    if (argc < 4 || !parse_camera_pose(argv[3], pose)) {
        log_error("usage: preview_model <model.gltf> <out.png> <x,y,z,yaw,pitch> [name=value ...]");
        return 2;
    }
    std::map<std::string, float> set = {{"view", 0.f},        {"width", 640.f},        {"height", 360.f},      {"samples", 32.f},
                                        {"bounces", 5.f},     {"threads", 12.f},       {"exposure", 0.f},      {"sun_azimuth", 47.49f},
                                        {"sun_elevation", 36.39f}, {"sun_strength", 3.f}, {"sun_size", 0.53f},
                                        {"sky", 1.f},         {"tonemapper", 0.f},    {"aux", 0.f},         {"time", 0.f},
                                        {"fov", 60.f},        {"people", 0.f}};
    EnvironmentData surroundings;
    for (int i = 4; i < argc; ++i) {
        const std::string text = argv[i];
        const size_t eq = text.find('=');
        if (text.starts_with("environment=")) {
            if (!environment_read(text.substr(eq + 1), surroundings)) return 1;
            continue;
        }
        if (eq == std::string::npos || !set.contains(text.substr(0, eq))) {
            log_error("unknown setting '{}'", text);
            return 2;
        }
        set[text.substr(0, eq)] = std::strtof(text.c_str() + eq + 1, nullptr);
    }
    ModelData model;
    WorldFile world;
    if (is_world(argv[1]) ? !world_read(argv[1], VKPLAY_SOURCE_ASSETS, world) || !world_load(world, model, {}) : !model_load(argv[1], model)) return 1;
    if (set["people"] != 0 && !people_of_model(argv[1], model, {})) return 1;
    pose_model(model, set["time"]);
    const uint64_t placed = placed_triangles(model);
    const RayScene scene = ray_scene_build(model, 0, UINT32_MAX, placed > kMostPlaced);

    const float az = glm::radians(set["sun_azimuth"]), el = glm::radians(set["sun_elevation"]);
    const Settings s = {.lights = find_lights(scene),
                        .to_sun = {std::sin(az) * std::cos(el), std::sin(el), std::cos(az) * std::cos(el)},
                        .sun = glm::vec3(1.0f, 0.96f, 0.90f) * set["sun_strength"],
                        .sun_radius = std::tan(glm::radians(set["sun_size"]) * 0.5f),
                        .bounces = static_cast<int>(set["bounces"]),
                        .view = static_cast<int>(set["view"]),
                        .sky_strength = set["sky"],
                        .photograph = surroundings.texels.empty() ? nullptr : &surroundings};
    const int width = std::clamp(static_cast<int>(set["width"]), 8, 4096), height = std::clamp(static_cast<int>(set["height"]), 8, 4096);
    const int samples = std::clamp(static_cast<int>(set["samples"]), 1, 65536);
    const float exposure = std::exp2(set["exposure"]);
    const glm::vec3 forward = camera_forward(pose), right = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
    const glm::vec3 up = glm::cross(right, forward);
    const float half = std::tan(glm::radians(std::clamp(set["fov"], 1.0f, 170.0f)) * 0.5f);

    const auto began = std::chrono::steady_clock::now();
    std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4);
    const bool aux = set["aux"] != 0, film = set["tonemapper"] == 1;
    FloatImage light_file = {.width = static_cast<uint32_t>(width), .height = static_cast<uint32_t>(height)};
    if (aux) light_file.rgb.resize(static_cast<size_t>(width) * height * 3);
    FloatImage albedo_file = light_file, normal_file = light_file;
    std::atomic<int> next = 0;
    const auto work = [&] {
        for (int y = next++; y < height; y = next++) {
            for (int x = 0; x < width; ++x) {
                Random random{(static_cast<uint64_t>(y) * width + x) * 0x9E3779B97F4A7C15ull + 1};
                random.next();
                glm::vec3 sum(0.0f), albedo(0.0f), normal(0.0f);
                for (int i = 0; i < samples; ++i) {
                    const float px = (static_cast<float>(x) + random.next()) / static_cast<float>(width) * 2 - 1;
                    const float py = 1 - (static_cast<float>(y) + random.next()) / static_cast<float>(height) * 2;
                    const float aspect = static_cast<float>(width) / static_cast<float>(height);
                    const glm::vec3 d = glm::normalize(forward + right * (px * half * aspect) + up * (py * half));
                    Guides guides;
                    const glm::vec3 c = trace(scene, s, pose.position, d, random, guides);
                    albedo += guides.albedo, normal += guides.normal;
                    if (std::isfinite(c.x + c.y + c.z)) sum += c;
                }
                sum /= static_cast<float>(samples);
                for (size_t k = 0, to = (static_cast<size_t>(y) * width + x) * 3; aux && k < 3; ++k) {
                    light_file.rgb[to + k] = sum[static_cast<int>(k)];
                    albedo_file.rgb[to + k] = albedo[static_cast<int>(k)] / static_cast<float>(samples);
                    normal_file.rgb[to + k] = normal[static_cast<int>(k)] / static_cast<float>(samples);
                }
                if (s.view == 0 || s.view == 4) sum = film ? aces(sum * exposure) : tone_map(sum * exposure);
                uint8_t* out = &pixels[(static_cast<size_t>(y) * width + x) * 4];
                for (int k = 0; k < 3; ++k) {
                    const float v = s.view == 2 || s.view == 3 || s.view == 5 ? sum[k] : to_srgb(std::max(sum[k], 0.0f));
                    out[k] = static_cast<uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
                }
                out[3] = 255;
            }
        }
    };
    std::vector<std::thread> threads;
    for (int i = 1; i < static_cast<int>(set["threads"]); ++i) threads.emplace_back(work);
    work();
    for (std::thread& thread : threads) thread.join();
    log_info("{} triangles, {} x {} x {} samples in {:.1f} s", placed, width, height, samples,
             std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count());
    const std::string out = argv[2];
    if (aux && !(write_pfm(out + ".light.pfm", light_file) && write_pfm(out + ".albedo.pfm", albedo_file) && write_pfm(out + ".normal.pfm", normal_file))) return 1;
    return write_png(argv[2], static_cast<uint32_t>(width), static_cast<uint32_t>(height), pixels.data()) ? 0 : 1;
}
