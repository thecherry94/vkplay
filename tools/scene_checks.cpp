#include "scene_checks.h"

#include "base/camera.h"
#include "base/platform.h"

#include <algorithm>
#include <cmath>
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
    if (++g_problems <= 40) log_error("{}", text);
}
int problems() { return g_problems; }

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
    const RayTriangle& t = scene.triangles[hit.triangle];
    const auto is_back = [&](const RayHit& h) { return h.found && !h.front && !m.materials[m.primitives[m.instances[scene.triangles[h.triangle].instance].primitive].material].double_sided; };
    if (!is_back(hit)) return;
    // Once in 100 000 a ray slips exactly between two triangles; its neighbours do not.
    int again = 0;
    for (const vec3& aside : {vec3(1e-4f, 0, -1e-4f), vec3(-1e-4f, 1e-4f, 0), vec3(0, -1e-4f, 1e-4f)}) again += is_back(ray_nearest(scene, o, glm::normalize(d + aside), 0.0f, 1e9f));
    if (again > 0 && ++count.backs <= 5) {
        const vec3 p = o + d * hit.t;
        problem("the back of a one-sided surface is visible at ({:.3f}, {:.3f}, {:.3f}), {}", p.x, p.y, p.z, node_of(m, t));
    }
}

// book-begin: overlaps
void check_overlaps(const RayScene& scene)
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
                const RayTriangle& other = scene.triangles[hit.triangle];
                const vec3 m = glm::cross(other.e1, other.e2);
                if (std::abs(glm::dot(glm::normalize(m), n)) < 0.9999f) continue;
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
        if (low < 0.02f) problem("material {} reflects only {:.3f} of the light", i, low);
        if (high > (m.metallic > 0.5f ? 1.0f : 0.90f)) problem("material {} reflects {:.3f} of the light", i, high);
        const float glow = std::max({m.emissive.x, m.emissive.y, m.emissive.z});
        if (glow > glow_limit) problem("material {} glows with {:.1f}, more than {:.1f}", i, glow, glow_limit);
    }
}

void check_poses(const RayScene& scene, const std::filesystem::path& file, const SceneLimits& limits)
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
        if (glm::any(glm::lessThan(p, limits.lowest)) || glm::any(glm::greaterThan(p, limits.highest))) problem("camera outside: {}", pose_text);
        float nearest = 1e9f;
        Rng rng(5);
        for (int i = 0; i < 3000; ++i) {
            const RayHit hit = ray_nearest(scene, p, random_direction(rng), 0, 1e9f);
            if (hit.found) nearest = std::min(nearest, hit.t);
        }
        if (nearest < 0.15f) problem("camera {} is only {:.2f} m from something", pose_text, nearest);   // the near plane is at 0.1 m
    }
    if (count < 4) problem("only {} camera poses", count);
    log_info("{} camera poses", count);
}

// Cubic between two keys, with the slope at each key taken from its two
// neighbours; at both ends the camera rests.
FlightKey flight_at(const std::vector<FlightKey>& keys, float time)
{
    size_t i = 0;
    while (i + 2 < keys.size() && keys[i + 1].time <= time) ++i;
    using Values = glm::mat2x3;   // position; yaw and pitch
    const auto values = [&](size_t k) { return Values(keys[k].position, vec3(keys[k].yaw, keys[k].pitch, 0)); };
    const auto slope = [&](size_t k) { return k == 0 || k + 1 == keys.size() ? Values(0.0f) : (values(k + 1) - values(k - 1)) / (keys[k + 1].time - keys[k - 1].time); };
    const float length = keys[i + 1].time - keys[i].time, t = std::clamp((time - keys[i].time) / length, 0.0f, 1.0f), t2 = t * t, t3 = t2 * t;
    const Values v = values(i) * (2 * t3 - 3 * t2 + 1) + slope(i) * ((t3 - 2 * t2 + t) * length) + values(i + 1) * (3 * t2 - 2 * t3) + slope(i + 1) * ((t3 - t2) * length);
    return {time, v[0], v[1].x, v[1].y};
}

void check_flight(const RayScene& scene, const std::filesystem::path& file, const SceneLimits& limits)
{
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) {
        problem("cannot read {}", path_text(file));
        return;
    }
    std::vector<FlightKey> keys;
    std::istringstream lines(std::string(bytes.begin(), bytes.end()));
    for (std::string line; std::getline(lines, line);) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream words(line);
        FlightKey k{};
        if (!(words >> k.time >> k.position.x >> k.position.y >> k.position.z >> k.yaw >> k.pitch) || (!keys.empty() && k.time <= keys.back().time)) {
            problem("not a key of a flight: {}", line);
            return;
        }
        keys.push_back(k);
    }
    if (keys.size() < 2) {
        problem("only {} keys in the flight", keys.size());
        return;
    }
    const float from = keys.front().time, length = keys.back().time - from;
    constexpr int kFrames = 300;
    float closest = 1e9f, fastest = 0, turning = 0;
    Rng rng(6);
    FlightKey last = keys.front();
    for (int f = 0; f <= kFrames; ++f) {
        const FlightKey now = flight_at(keys, from + length * static_cast<float>(f) / kFrames);
        if (glm::any(glm::lessThan(now.position, limits.lowest)) || glm::any(glm::greaterThan(now.position, limits.highest))) problem("the flight leaves the scene after {:.1f} s", now.time);
        for (int i = 0; i < 300; ++i) {
            const RayHit hit = ray_nearest(scene, now.position, random_direction(rng), 0, 1e9f);
            if (hit.found) closest = std::min(closest, hit.t);
        }
        if (f > 0) {
            const float step = length / kFrames;
            fastest = std::max(fastest, glm::distance(now.position, last.position) / step);
            turning = std::max(turning, std::hypot(now.yaw - last.yaw, now.pitch - last.pitch) / step);
        }
        last = now;
    }
    log_info("a flight of {:.0f} s with {} keys: nothing closer than {:.2f} m, at most {:.2f} m/s and {:.0f} degrees/s", length, keys.size(), closest, fastest, turning);
    if (closest < 0.15f) problem("the flight comes within {:.2f} m of something", closest);
    if (fastest > 2.0f) problem("the flight reaches {:.2f} m/s", fastest);
    if (turning > 45.0f) problem("the flight turns by {:.0f} degrees/s", turning);
}

namespace {

using Touch = std::pair<uint32_t, uint32_t>;   // two instances, the smaller first

// Edges of some triangles of `from` that pass through triangles of `others`,
// another scene of the same model. Two bodies have to be asked both ways: a
// thin rod through a large face cuts it, but no edge of the face cuts the rod.
void crossings(const RayScene& from, const std::vector<uint32_t>& triangles, const RayScene& others, std::set<Touch>& out)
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
                const uint32_t other = others.triangles[hit.triangle].instance;
                if (other != triangle.instance) out.insert(std::minmax(triangle.instance, other));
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
