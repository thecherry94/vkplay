#include "scene_checks.h"

#include "base/camera.h"
#include "base/platform.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <utility>

using glm::vec2, glm::vec3;

namespace {

int g_problems = 0;

}   // namespace

void problem(const std::string& text)
{
    if (++g_problems <= 120) log_error("{}", text);
}
int problems() { return g_problems; }

void take_away(ModelData& model, Instance& instance)
{
    model.primitives.push_back({.material = model.primitives[instance.primitive].material});
    instance.primitive = static_cast<uint32_t>(model.primitives.size() - 1);
}

vec3 random_direction(Rng& rng)
{
    const float y = rng.in(-1, 1), a = rng.in(0, 6.2831853f), r = std::sqrt(std::max(1 - y * y, 0.0f));
    return {r * std::cos(a), y, r * std::sin(a)};
}

namespace {

std::string node_of(const ModelData& m, const RayTriangle& t)
{
    const Primitive& p = m.primitives[m.instances[t.instance].primitive];
    return std::format("instance {} (material {})", t.instance, p.material);
}

}   // namespace

void check_ray(const RayScene& scene, const WayOut& out, vec3 o, vec3 d, RayCount& count)
{
    ++count.rays;
    const RayHit hit = ray_nearest(scene, o, d, 0.0f, 1e9f);
    if (!hit.found) {
        if (!out(o, d) && ++count.leaks <= 5) {
            problem("light leaks in: nothing from ({:.3f}, {:.3f}, {:.3f}) towards ({:.3f}, {:.3f}, {:.3f})", o.x, o.y, o.z, d.x, d.y, d.z);
        }
        return;
    }
    const ModelData& m = *scene.model;
    const RayTriangle t = ray_triangle(scene, hit);
    // A lamp looks the same from behind: one may see into the end of a tube of neon.
    const auto is_back = [&](const RayHit& h) {
        if (!h.found || h.front) return false;
        const MaterialData& material = m.materials[m.primitives[m.instances[ray_triangle(scene, h).instance].primitive].material];
        return !material.double_sided && material.emissive == vec3(0);
    };
    if (!is_back(hit)) return;
    // Once in 100 000 a ray slips exactly between two triangles; its neighbours do not.
    int again = 0;
    for (const vec3& aside : {vec3(1e-4f, 0, -1e-4f), vec3(-1e-4f, 1e-4f, 0), vec3(0, -1e-4f, 1e-4f)}) again += is_back(ray_nearest(scene, o, glm::normalize(d + aside), 0.0f, 1e9f));
    if (again > 0 && ++count.backs <= 5) {
        const vec3 p = o + d * hit.t;
        problem("the back of a one-sided surface is visible at ({:.3f}, {:.3f}, {:.3f}) from ({:.2f}, {:.2f}, {:.2f}), {}", p.x, p.y, p.z, o.x, o.y, o.z, node_of(m, t));
    }
}

// book-begin: overlaps
void check_overlaps(const RayScene& scene, bool facing_alike)
{
    Rng rng(4);
    size_t found = 0;
    std::set<std::pair<uint32_t, uint32_t>> pairs;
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
                const RayTriangle other = ray_triangle(scene, hit);
                const vec3 m = glm::cross(other.e1, other.e2);
                const float alike = glm::dot(glm::normalize(m), n) * (t.mirrored == other.mirrored ? 1.0f : -1.0f);
                if ((facing_alike ? alike : std::abs(alike)) < 0.9999f) continue;
                if (facing_alike) {     // two of the same plain colour cannot be told apart either
                    const uint32_t mine = scene.model->primitives[scene.model->instances[t.instance].primitive].material;
                    if (mine == scene.model->primitives[scene.model->instances[other.instance].primitive].material && scene.model->materials[mine].tex_base_color < 0) continue;
                }
                ++found;
                // Each pair of parts once.
                if (pairs.insert({std::min(t.instance, other.instance), std::max(t.instance, other.instance)}).second) problem("two surfaces in the same place at ({:.4f}, {:.4f}, {:.4f}): {} and {}", p.x, p.y, p.z, node_of(*scene.model, t), node_of(*scene.model, other));
            }
        }
    }
    log_info("{} places where surfaces coincide", found);
}
// book-end: overlaps

namespace {

float to_linear(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }

}   // namespace

static bool begins_like(const MaterialData& material, std::initializer_list<const char*> names)
{
    return std::ranges::any_of(names, [&](const char* name) { return material.name.starts_with(name); });
}

void check_cloth(const ModelData& model, std::initializer_list<const char*> thin, std::initializer_list<const char*> thick)
{
    size_t found = 0;
    for (const MaterialData& m : model.materials) {
        if (m.emissive != vec3(0)) continue;        // a lamp may have the name of the cloth above it
        if (begins_like(m, thin)) {
            ++found;
            if (m.leaf < 0.2f || m.leaf > 0.4f) problem("'{}' is thin cloth and lets {:.2f} of the light through", m.name, m.leaf);
            if (!m.double_sided) problem("'{}' is thin cloth and cannot be seen from behind", m.name);
        }
        if (begins_like(m, thick) && m.leaf > 0) problem("light comes through '{}'", m.name);
    }
    if (found == 0) problem("no thin cloth in the scene");
    log_info("{} materials of thin cloth", found);
}

void cloth_lets_through(ModelData& model, std::initializer_list<const char*> names, float share)
{
    for (MaterialData& m : model.materials) {
        if (begins_like(m, names)) m.leaf = share;
    }
}

// By day no lamp of ours is seen: a sign that only glows is a blank board then.
void check_signs(const ModelData& model)
{
    size_t signs = 0;
    for (const MaterialData& m : model.materials) {
        if (m.tex_emissive < 0) continue;
        ++signs;
        if (m.tex_base_color < 0) problem("'{}' shows a picture as long as it glows, and nothing by day", m.name);
    }
    log_info("{} materials glow with a picture", signs);
}
void signs_go_blank(ModelData& model)
{
    for (MaterialData& m : model.materials) if (m.tex_emissive >= 0) m.tex_base_color = -1;
}

void check_materials(const ModelData& model, float glow_limit)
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
        if (m.pane > 0.0f || m.clear > 0.0f) continue;        // its colour is a tint: light that passes
        if (low < 0.02f) problem("material {} reflects only {:.3f} of the light", i, low);
        if (high > (m.metallic > 0.5f ? 1.0f : 0.90f)) problem("material {} reflects {:.3f} of the light", i, high);
        const float glow = std::max({m.emissive.x, m.emissive.y, m.emissive.z});
        if (glow > glow_limit) problem("material {} glows with {:.1f}, more than {:.1f}", i, glow, glow_limit);
    }
}

std::vector<NamedPose> read_poses(const std::filesystem::path& file)
{
    std::vector<NamedPose> poses;
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) problem("cannot read {}", path_text(file));
    std::istringstream text(std::string(bytes.begin(), bytes.end()));
    for (std::string line; std::getline(text, line);) {
        const size_t at = line.find("--camera ");
        if (line.starts_with("#") || at == std::string::npos) continue;
        std::string pose_text;
        std::istringstream(line.substr(at + 9)) >> pose_text;
        CameraPose pose;
        if (parse_camera_pose(pose_text, pose)) poses.push_back({line.substr(0, line.find(' ')), pose});
        else problem("not a camera pose: {}", line);
    }
    return poses;
}

void check_poses(const RayScene& scene, const std::filesystem::path& file, const SceneLimits& limits)
{
    const std::vector<NamedPose> poses = read_poses(file);
    for (const NamedPose& view : poses) {
        const vec3 p = view.pose.position;
        if (glm::any(glm::lessThan(p, limits.lowest)) || glm::any(glm::greaterThan(p, limits.highest))) problem("camera outside: {}", view.name);
        float nearest = 1e9f;
        Rng rng(5);
        for (int i = 0; i < 3000; ++i) {
            const RayHit hit = ray_nearest(scene, p, random_direction(rng), 0, 1e9f);
            if (hit.found) nearest = std::min(nearest, hit.t);
        }
        if (nearest < 0.15f) problem("camera {} is only {:.2f} m from something", view.name, nearest);   // the near plane is at 0.1 m
    }
    if (poses.size() < 4) problem("only {} camera poses", poses.size());
    log_info("{} camera poses", poses.size());
}

// Cubic between two keys, with the slope at each key taken from its two
// neighbours; at both ends the camera rests.
std::vector<CameraKey> read_flight(const std::filesystem::path& file)
{
    std::vector<uint8_t> bytes;
    std::vector<CameraKey> keys;
    uint32_t line = 0;
    if (!read_file(file, bytes)) problem("cannot read {}", path_text(file));
    else if (!parse_camera_flight(std::string(bytes.begin(), bytes.end()), keys, line)) problem("line {} is not a key of a flight", line);
    return keys;
}

void check_flight(const RayScene& scene, const std::filesystem::path& file, const SceneLimits& limits)
{
    const std::vector<CameraKey> keys = read_flight(file);
    if (keys.empty()) return;
    const float length = keys.back().seconds;
    constexpr int kFrames = 300;
    float closest = 1e9f, when = 0, fastest = 0, turning = 0;
    Rng rng(6);
    CameraPose last = keys.front().pose;
    for (int f = 0; f <= kFrames; ++f) {
        const float seconds = length * static_cast<float>(f) / kFrames;
        const CameraPose now = camera_flight_pose(keys, seconds);
        if (glm::any(glm::lessThan(now.position, limits.lowest)) || glm::any(glm::greaterThan(now.position, limits.highest))) problem("the flight leaves the scene after {:.1f} s", seconds);
        for (int i = 0; i < 300; ++i) {
            const RayHit hit = ray_nearest(scene, now.position, random_direction(rng), 0, 1e9f);
            if (hit.found && hit.t < closest) closest = hit.t, when = seconds;
        }
        if (f > 0) {
            const float step = length / kFrames, turned = std::acos(std::clamp(glm::dot(camera_forward(now), camera_forward(last)), -1.0f, 1.0f));
            fastest = std::max(fastest, glm::distance(now.position, last.position) / step);
            turning = std::max(turning, glm::degrees(turned) / step);
        }
        last = now;
    }
    log_info("a flight of {:.0f} s with {} keys: nothing closer than {:.2f} m (after {:.1f} s), at most {:.2f} m/s and {:.0f} degrees/s", length, keys.size(), closest, when, fastest, turning);
    if (closest < 0.15f) problem("the flight comes within {:.2f} m of something", closest);
    if (fastest > limits.hurry) problem("the flight reaches {:.2f} m/s", fastest);
    if (turning > 45.0f) problem("the flight turns by {:.0f} degrees/s", turning);
}

namespace {

using Touch = std::pair<uint32_t, uint32_t>;   // two instances, the smaller first

// Edges of some triangles of `from` that pass through triangles of `others`,
// another scene of the same model. Two bodies have to be asked both ways: a
// thin rod through a large face cuts it, but no edge of the face cuts the rod.
// Below `floor` they do not count.
void crossings(const RayScene& from, const std::vector<uint32_t>& triangles, const RayScene& others, std::set<Touch>& out, float floor = -1e9f)
{
    std::vector<RayHit> hits;
    for (const uint32_t t : triangles) {
        const RayTriangle& triangle = from.triangles[t];
        const vec3 corners[] = {triangle.a, triangle.a + triangle.e1, triangle.a + triangle.e2};
        for (int i = 0; i < 3; ++i) {
            const vec3 along = corners[(i + 1) % 3] - corners[i];
            const float length = glm::length(along);
            if (length < 1e-5f) continue;
            ray_all(others, corners[i], along / length, 0.0f, length, hits);
            for (const RayHit& hit : hits) {
                const uint32_t other = ray_triangle(others, hit).instance;
                if (other != triangle.instance && (corners[i] + along * (hit.t / length)).y > floor) out.insert(std::minmax(triangle.instance, other));
            }
        }
    }
}

std::vector<uint32_t> all_triangles(const RayScene& scene)
{
    std::vector<uint32_t> all(scene.triangles.size());
    std::iota(all.begin(), all.end(), 0u);
    return all;
}

struct Box {
    vec3 lo = vec3(1e9f), hi = vec3(-1e9f);
    void add(vec3 p) { lo = glm::min(lo, p), hi = glm::max(hi, p); }
};
// The triangles that reach into one of the boxes.
std::vector<uint32_t> triangles_in(const RayScene& scene, const std::vector<Box>& boxes)
{
    std::vector<uint32_t> found;
    for (uint32_t t = 0; t < scene.triangles.size(); ++t) {
        const RayTriangle& r = scene.triangles[t];
        Box own;
        for (const vec3 p : {r.a, r.a + r.e1, r.a + r.e2}) own.add(p);
        const auto meets = [&](const Box& b) { return glm::all(glm::lessThanEqual(own.lo, b.hi)) && glm::all(glm::greaterThanEqual(own.hi, b.lo)); };
        if (std::any_of(boxes.begin(), boxes.end(), meets)) found.push_back(t);
    }
    return found;
}

bool glows(const ModelData& m, uint32_t instance)
{
    const vec3 glow = m.materials[m.primitives[m.instances[instance].primitive].material].emissive;
    return std::max({glow.x, glow.y, glow.z}) > 0;
}

// book-begin: check-seam
// Where a movement starts again: the same value, and no sharper bend than elsewhere on its way.
void check_seam(const AnimationData& data, const AnimationClip& clip, const AnimationChannel& channel)
{
    constexpr float step = 1.0f / 60;
    const auto value = [&](float time) { return animation_value(data, channel, time); };
    const auto bend = [](const glm::vec4& before, const glm::vec4& here, const glm::vec4& after) { return glm::length(after - 2.0f * here + before); };
    float usual = 0;
    for (float t = step; t + step < clip.length; t += step) usual = std::max(usual, bend(value(t - step), value(t), value(t + step)));
    const float gap = glm::length(value(0) - value(clip.length)), seam = bend(value(clip.length - step), value(0), value(step));
    if (gap > 1e-4f || seam > 1.2f * usual + 1e-5f) problem("'{}' jumps when it starts again: by {:.5f}, bends by {:.5f}, elsewhere {:.5f} at most", clip.name, gap, seam, usual);
}
// book-end: check-seam

}   // namespace

void check_hanging(const RayScene& scene, const std::function<bool(const NodeData&)>& hangs, size_t expected)
{
    const ModelData& m = *scene.model;
    std::vector<size_t> node_of(m.instances.size());
    for (size_t n = 0; n < m.nodes.size(); ++n) {
        for (uint32_t i = 0; i < m.meshes[m.nodes[n].mesh].primitive_count; ++i) node_of[m.nodes[n].first_instance + i] = n;
    }
    size_t count = 0;
    for (size_t n = 0; n < m.nodes.size(); ++n) {
        if (!hangs(m.nodes[n])) continue;
        ++count;
        const uint32_t first = m.nodes[n].first_instance;
        const RayScene own = ray_scene_build(m, first, first + m.meshes[m.nodes[n].mesh].primitive_count);
        std::set<Touch> touches;
        crossings(own, all_triangles(own), scene, touches);
        crossings(scene, triangles_in(scene, {{own.nodes[0].min, own.nodes[0].max}}), own, touches);
        std::set<size_t> others;
        for (const Touch& touch : touches) others.insert({node_of[touch.first], node_of[touch.second]});
        others.erase(n);
        if (others.size() == 1) continue;
        std::string numbers;
        for (const size_t other : others) numbers += std::format(" {}", other);
        const vec3 at = m.nodes[n].world[3];
        problem("what hangs at ({:.2f}, {:.2f}, {:.2f}) touches {} objects instead of one:{}", at.x, at.y, at.z, others.size(), numbers);
    }
    log_info("{} things hang over the lane", count);
    if (count != expected) problem("{} things hang over the lane, not {}", count, expected);
}

namespace {

// Sixty times a second: how fast the corners of the things are, in m/s, and how far they turn, in degrees.
std::pair<float, float> speed_and_turn(const ModelData& m, const std::vector<NodeData>& things, float seconds)
{
    std::vector<NodePose> poses;
    std::vector<glm::mat4> now, before;
    float fastest = 0, widest = 0;
    for (int frame = 0; frame <= static_cast<int>(seconds * 60); ++frame) {
        animation_worlds(m.animation, frame / 60.0, poses, now);
        for (const NodeData& thing : things) {
            const glm::mat4 &world = now[thing.moving], was = frame ? before[thing.moving] : world;
            const MeshRange mesh = m.meshes[thing.mesh];
            for (uint32_t k = mesh.first_primitive; k < mesh.first_primitive + mesh.primitive_count; ++k) {
                for (int c = 0; c < 8; ++c) {
                    const vec3 lo = m.primitives[k].min, hi = m.primitives[k].max;
                    const glm::vec4 p(c & 1 ? hi.x : lo.x, c & 2 ? hi.y : lo.y, c & 4 ? hi.z : lo.z, 1);
                    fastest = std::max(fastest, glm::length(vec3(world * p - was * p)) * 60);
                }
            }
            const glm::mat3 turned = glm::mat3(world) * glm::transpose(glm::mat3(thing.world));
            widest = std::max(widest, glm::degrees(std::acos(std::clamp((turned[0][0] + turned[1][1] + turned[2][2] - 1) / 2, -1.0f, 1.0f))));
        }
        before = now;
    }
    return {fastest, widest};
}

// book-begin: check-lamps
// Lamps that move: what the renderer knows about them beforehand was made for
// their size and for the place they have in the file.
void check_lamps(const ModelData& m, const std::vector<NodeData>& things, float seconds, const MoveLimits& limits)
{
    std::vector<NodePose> poses;
    std::vector<glm::mat4> now;
    float furthest = 0, grown = 0;
    size_t lamps = 0;
    for (const NodeData& thing : things) {
        for (uint32_t i = thing.first_instance; i < thing.first_instance + m.meshes[thing.mesh].primitive_count; ++i) lamps += glows(m, i);
    }
    for (int frame = 0; frame <= static_cast<int>(seconds * 60); ++frame) {
        animation_worlds(m.animation, frame / 60.0, poses, now);
        for (const NodeData& thing : things) {
            const glm::mat4& world = now[thing.moving];
            for (uint32_t k = 0; k < m.meshes[thing.mesh].primitive_count; ++k) {
                if (!glows(m, thing.first_instance + k)) continue;
                const Primitive& p = m.primitives[m.instances[thing.first_instance + k].primitive];
                for (int c = 0; c < 8; ++c) {
                    const glm::vec4 corner(c & 1 ? p.max.x : p.min.x, c & 2 ? p.max.y : p.min.y, c & 4 ? p.max.z : p.min.z, 1);
                    furthest = std::max(furthest, glm::length(vec3(world * corner - thing.world * corner)));
                }
                for (int axis = 0; axis < 3; ++axis) grown = std::max(grown, std::abs(glm::length(vec3(world[axis])) / glm::length(vec3(thing.world[axis])) - 1));
            }
        }
    }
    log_info("{} lamps move, at most {:.3f} m away from their place", lamps, furthest);
    if (lamps != limits.lamps) problem("{} lamps move, not {}", lamps, limits.lamps);
    if (furthest > limits.astray) problem("a lamp gets {:.2f} m away from its place", furthest);
    if (grown > 1e-3f) problem("a lamp changes its size by {:.0f} %", 100 * grown);
}
// book-end: check-lamps

}   // namespace

void check_moves(ModelData& m, const MoveLimits& limits)
{
    if (m.moving_instances == 0 || m.animation.clips.empty()) return problem("nothing moves");
    float longest = 0;
    for (const AnimationClip& clip : m.animation.clips) {
        longest = std::max(longest, clip.length);
        for (const AnimationChannel& channel : clip.channels) check_seam(m.animation, clip, channel);
    }
    std::vector<NodeData> things;
    for (const NodeData& node : m.nodes) {
        if (node.moving != kNoNode) things.push_back(node);
    }
    const auto [fastest, widest] = speed_and_turn(m, things, longest);
    if (fastest > limits.fastest) problem("something moves at {:.2f} m/s", fastest);
    if (widest > limits.widest) problem("something turns by {:.0f} degrees", widest);
    check_lamps(m, things, longest, limits);

    // Which instances belong together: they hang on the same thing.
    const uint32_t first_moving = static_cast<uint32_t>(m.instances.size()) - m.moving_instances;
    std::vector<uint32_t> family(m.instances.size(), kNoNode);
    for (const NodeData& thing : things) {
        uint32_t top = thing.moving;
        while (m.animation.nodes[top].parent != kNoNode) top = m.animation.nodes[top].parent;
        for (uint32_t i = 0; i < m.meshes[thing.mesh].primitive_count; ++i) family[thing.first_instance + i] = top;
    }

    // All moments to look at; the first is the pose in the file.
    constexpr int kMoments = 48;
    std::vector<std::vector<glm::mat4>> moments(1 + kMoments);
    std::vector<NodePose> poses;
    for (int i = 0; i < kMoments; ++i) animation_worlds(m.animation, (i + 0.5) * longest / kMoments, poses, moments[1 + i]);
    const auto place = [&](const NodeData& thing, size_t moment) { return moment ? moments[moment][thing.moving] : thing.world; };

    // What still triangles anything could ever meet.
    std::vector<Box> reach;
    for (const NodeData& thing : things) {
        for (uint32_t k = 0; k < m.meshes[thing.mesh].primitive_count; ++k) {
            const Primitive& p = m.primitives[m.instances[thing.first_instance + k].primitive];
            Box box;
            for (size_t i = 0; i < moments.size(); ++i) {
                for (int c = 0; c < 8; ++c) box.add(vec3(place(thing, i) * glm::vec4(c & 1 ? p.max.x : p.min.x, c & 2 ? p.max.y : p.min.y, c & 4 ? p.max.z : p.min.z, 1)));
            }
            reach.push_back(box);
        }
    }
    const RayScene still = ray_scene_build(m, 0, first_moving);
    const std::vector<uint32_t> close = triangles_in(still, reach);
    const auto touching = [&](size_t moment) {
        for (const NodeData& thing : things) {
            for (uint32_t i = 0; i < m.meshes[thing.mesh].primitive_count; ++i) m.instances[thing.first_instance + i].world = place(thing, moment);
        }
        const RayScene moving = ray_scene_build(m, first_moving);
        std::set<Touch> all;
        crossings(moving, all_triangles(moving), still, all);
        crossings(moving, all_triangles(moving), moving, all);
        crossings(still, close, moving, all);
        std::erase_if(all, [&](const Touch& t) { return family[t.first] == family[t.second]; });
        return all;
    };
    const auto name = [&](uint32_t i) {
        const vec3 at = m.instances[i].world[3];
        return std::format("instance {} (material {}) at ({:.2f}, {:.2f}, {:.2f})", i, m.primitives[m.instances[i].primitive].material, at.x, at.y, at.z);
    };

    // What a part touches where the file puts it, it hangs from or stands on.
    // Two things that move may not touch even there, and lamps nothing at all.
    // More than that is a collision.
    const std::set<Touch> at_rest = touching(0);
    for (const Touch& t : at_rest) {
        if (t.first >= first_moving) problem("{} and {} touch before they move", name(t.first), name(t.second));
        else if (glows(m, t.second)) problem("a lamp, {}, touches {} before it moves", name(t.second), name(t.first));
    }
    std::set<Touch> later;
    for (size_t i = 1; i < moments.size(); ++i) later.merge(touching(i));
    std::erase_if(later, [&](const Touch& t) { return at_rest.contains(t); });
    for (const Touch& t : later) problem("{} runs into {}", name(t.second), name(t.first));
    log_info("{} things move, again after at most {:.0f} s: at most {:.2f} m/s and {:.0f} degrees, {} touch what they should not",
             things.size(), longest, fastest, widest, later.size());
}

namespace {

// How much of the figure a camera sees, in parts of its corners.
float share_in_view(const RayScene& still, const std::vector<vec3>& corners, const CameraPose& camera)
{
    const glm::mat4 see = camera_projection(camera.fov_y, 16.0f / 9.0f) * camera_view(camera);
    size_t seen = 0;
    for (const vec3 p : corners) {
        const glm::vec4 on_screen = see * glm::vec4(p, 1);
        if (on_screen.w <= 0 || std::abs(on_screen.x) > on_screen.w || std::abs(on_screen.y) > on_screen.w) continue;
        const vec3 way = p - camera.position;
        seen += !ray_is_blocked(still, camera.position, glm::normalize(way), 0.0f, glm::length(way));
    }
    return static_cast<float>(seen) / static_cast<float>(corners.size());
}

}   // namespace

void check_walk(ModelData& m, const std::vector<NamedPose>& views, const std::vector<CameraKey>& flight, const WalkLimits& limits)
{
    // The figure: what is bent, and what hangs on the joints.
    std::vector<const NodeData*> bent, held;
    for (const NodeData& node : m.nodes) {
        if (node.skin != kNoSkin) bent.push_back(&node);
    }
    if (bent.size() < 2) return problem("nobody walks");
    const std::vector<uint32_t>& joints = m.skins[bent[0]->skin].joints;
    for (const NodeData& node : m.nodes) {
        for (uint32_t up = node.moving; node.skin == kNoSkin && up != kNoNode; up = m.animation.nodes[up].parent) {
            if (std::find(joints.begin(), joints.end(), up) == joints.end()) continue;
            held.push_back(&node);
            break;
        }
    }
    const uint32_t first_moving = static_cast<uint32_t>(m.instances.size()) - m.moving_instances;
    uint32_t first = bent[0]->first_instance;
    for (const NodeData* node : held) first = std::min(first, node->first_instance);
    const NodeData &clothes = *bent[0], &legs = *bent[1];
    const auto part_of = [&](const NodeData& node, uint32_t instance) { return instance >= node.first_instance && instance < node.first_instance + m.meshes[node.mesh].primitive_count; };
    float length = 0;
    for (const AnimationClip& clip : m.animation.clips) {
        for (const AnimationChannel& c : clip.channels) {
            if (c.pose == m.animation.nodes[joints[0]].pose) length = clip.length;
        }
    }
    if (length <= 0) return problem("the figure does not walk");

    // Corners of the figure where it is now.
    const auto corners = [&](const NodeData& node, uint32_t every) {
        std::vector<vec3> all;
        for (uint32_t k = 0; k < m.meshes[node.mesh].primitive_count; ++k) {
            const Instance& instance = m.instances[node.first_instance + k];
            const Primitive& p = m.primitives[instance.primitive];
            for (uint32_t v = 0; v < p.vertex_count; v += every) all.push_back(vec3(instance.world * glm::vec4(m.vertices[p.first_vertex + v].position, 1)));
        }
        return all;
    };
    const auto whole = [&](uint32_t every) {
        std::vector<vec3> all;
        for (const auto* list : {&bent, &held}) {
            for (const NodeData* node : *list) {
                const std::vector<vec3> some = corners(*node, every);
                all.insert(all.end(), some.begin(), some.end());
            }
        }
        return all;
    };

    // Sixty times a second: soles, and room for the cameras.
    float slide = 0, deepest = 0, highest = 0, room = 1e9f, least_room = 1e9f;
    std::string least_view;
    std::vector<vec3> put_down;            // where a corner that touches the ground touched it first
    std::vector<uint8_t> touches;
    const int frames = static_cast<int>(length * 60);
    for (int f = 0; f < frames; ++f) {
        const float seconds = static_cast<float>(f) / 60;
        pose_model(m, seconds);
        const std::vector<vec3> now = corners(legs, 1);
        put_down.resize(now.size()), touches.resize(now.size());
        float lowest = 1e9f;
        for (size_t v = 0; v < now.size(); ++v) {
            lowest = std::min(lowest, now[v].y);
            const bool here = now[v].y < 0.003f;
            if (here && touches[v]) slide = std::max(slide, glm::distance(now[v], put_down[v]));
            else put_down[v] = now[v];
            touches[v] = here;
        }
        deepest = std::min(deepest, lowest), highest = std::max(highest, lowest);
        if (f % 4) continue;
        const vec3 camera = flight.empty() ? vec3(1e9f) : camera_flight_pose(flight, seconds).position;
        for (const vec3 p : whole(2)) {
            room = std::min(room, glm::distance(p, camera));
            for (const NamedPose& view : views) {
                const float here = glm::distance(p, view.pose.position);
                if (here < least_room) least_room = here, least_view = view.name;
            }
        }
    }
    if (slide > 0.008f) problem("a sole slides by {:.0f} mm", 1000 * slide);
    if (deepest < -0.004f) problem("a foot is {:.1f} mm in the ground", -1000 * deepest);
    if (highest > 0.008f) problem("the figure is {:.1f} mm above the ground", 1000 * highest);
    if (room < 0.40f) problem("the flight comes within {:.2f} m of the figure", room);
    if (least_room < 0.20f) problem("the figure comes within {:.2f} m of the view '{}'", least_room, least_view);

    // At moments that fall on all parts of a step: collisions.
    const RayScene still = ray_scene_build(m, 0, first_moving);
    std::set<Touch> walked_into, clothes_open, others;
    std::map<Touch, float> when;
    size_t triangles = 0;
    for (float seconds = 0.03f; seconds < length; seconds += 0.14f) {
        pose_model(m, seconds);
        const RayScene figure = ray_scene_build(m, first), moving = ray_scene_build(m, first_moving, first);
        const std::vector<uint32_t> all = all_triangles(figure);
        triangles = all.size();
        const Box box{figure.nodes[0].min, figure.nodes[0].max};
        std::set<Touch> now;
        for (const RayScene* scene : {&still, &moving}) {
            crossings(figure, all, *scene, now, 0.02f);
            crossings(*scene, triangles_in(*scene, {box}), figure, now, 0.02f);
        }
        for (const Touch& t : now) when.try_emplace(t, seconds);
        walked_into.merge(now);
        now.clear();
        crossings(figure, all, figure, now);
        for (const Touch& t : now) {
            const auto between = [&](const NodeData& a, const NodeData& b) { return (part_of(a, t.first) && part_of(b, t.second)) || (part_of(b, t.first) && part_of(a, t.second)); };
            if (between(clothes, legs)) clothes_open.insert(t), when.try_emplace(t, seconds);
        }
    }
    for (const Touch& t : walked_into) {
        const vec3 at = m.instances[t.first].world[3];
        problem("after {:.2f} s the figure walks into instance {} (material {}) at ({:.2f}, {:.2f}, {:.2f})", when[t], t.first, m.primitives[m.instances[t.first].primitive].material, at.x, at.y, at.z);
    }
    for (const Touch& t : clothes_open) problem("after {:.2f} s a leg comes through the clothes", when[t]);
    if (triangles > limits.triangles) problem("the figure has {} triangles, more than {}", triangles, limits.triangles);

    // The seam.
    for (const float seconds : {0.0f, length - 0.001f}) {
        pose_model(m, seconds);
        const std::vector<vec3> some = whole(7);
        const auto look = [&](const std::string& name, const CameraPose& pose) {
            const float share = share_in_view(still, some, pose);
            if (share == 0) return;
            const float away = glm::distance(some[0], pose.position);
            if (std::find(limits.far_views.begin(), limits.far_views.end(), name) != limits.far_views.end()) log_info("'{}' sees {:.0f} % of the figure after {:.0f} s, {:.0f} m away", name, 100 * share, seconds, away);
            else problem("'{}' sees {:.0f} % of the figure after {:.0f} s, where the walk starts again", name, 100 * share, seconds);
        };
        for (const NamedPose& view : views) look(view.name, view.pose);
        if (!flight.empty()) look("the flight", camera_flight_pose(flight, seconds));
    }
    pose_model(m, 0);
    log_info("somebody walks for {:.0f} s, {} triangles: soles slide by {:.1f} mm at most and are {:.1f} to {:.1f} mm above the ground; {:.2f} m from the flight, {:.2f} m from '{}'",
             length, triangles, 1000 * slide, 1000 * deepest, 1000 * highest, room, least_room, least_view);
}

void check_size(const RayScene& scene, const SceneLimits& limits)
{
    log_info("{} triangles in the scene, {} stored", scene.triangles.size(), scene.model->indices.size() / 3);
    if (scene.triangles.size() > limits.triangles) problem("more than {} triangles", limits.triangles);
    size_t lamps = 0;
    for (const RayTriangle& t : scene.triangles) {
        const vec3 glow = scene.model->materials[scene.model->primitives[scene.model->instances[t.instance].primitive].material].emissive;
        lamps += std::max({glow.x, glow.y, glow.z}) > 0;
    }
    log_info("{} of them glow", lamps);
    if (lamps > limits.lamps) problem("{} glowing triangles, more than {}", lamps, limits.lamps);
}

bool load_quietly(const std::filesystem::path& gltf, const std::filesystem::path& log_file, ModelData& model)
{
    log_open(log_file);
    if (!model_load(gltf, model)) return false;
    std::vector<uint8_t> bytes;
    if (!read_file(log_file, bytes) || bytes.empty()) problem("the log cannot be read");
    if (std::string(bytes.begin(), bytes.end()).find("[warn]") != std::string::npos) problem("loading gave warnings");
    return true;
}
