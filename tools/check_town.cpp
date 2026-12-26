// Checks the quarter around the mender's lane (tools/town) without a GPU:
//   check_town <town.gltf> [--catch what]
//   check_town <town.gltf> --ray x,y,z x,y,z      lists what lies between two points, to find out how a ray got somewhere
//   what: texture, lamp, inside_out, coplanar, leak, blocked, twins, flicker, heavy, lids, seam, blank, bare, kerb, way, face, prints
// It reads poses.txt, flight.txt and walk.txt beside the file. As the checks of the other scenes: it loads without a warning, nothing
// is inside out, no two surfaces lie in the same place, the cameras have room. Besides: whoever walks the main streets
// finds no wall in the way, and does not come past the same sign twice in one view; and the whole stays within what we want to load,
// store and light.
// --catch damages the loaded scene first and succeeds only if that is noticed.
#include "people_ways.h"
#include "scene_checks.h"

#include "base/particles.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <span>
#include <string>

using glm::vec2, glm::vec3, glm::mat4;

namespace {

// The streets, as the generator plans them (town/town.h): along the middle of the road, and how much of it must be free on both sides.
struct Way {
    const char* name;
    vec2 from, to;
    float half;
};
constexpr Way kWays[] = {{"the lane's mouth", {0.4f, -10}, {0.9f, -17.6f}, 0.6f},  {"the cross street", {1.5f, -18.7f}, {25, -18.7f}, 1.2f},   {"the cross street, west", {-4.5f, -17.6f}, {-46, -18.6f}, 0.6f},
                         {"the square", {25, -18.8f}, {31.5f, -23.2f}, 0.7f},     {"to the gate", {31.5f, -23.2f}, {37, -36}, 0.7f},           {"the long street", {38, -37}, {38, -199}, 2.6f},
                         {"the back street", {36, -95}, {-46, -95}, 1.2f},        {"the street in the west", {-47, -94}, {-47, 18}, 1.2f}};

struct Bounds {
    vec3 low = vec3(1e9f), high = vec3(-1e9f);
};
Bounds bounds_of(const Primitive& p, const mat4& world)
{
    Bounds b;
    for (int i = 0; i < 8; ++i) {
        const vec3 corner = world * glm::vec4(i & 1 ? p.max.x : p.min.x, i & 2 ? p.max.y : p.min.y, i & 4 ? p.max.z : p.min.z, 1);
        b.low = glm::min(b.low, corner), b.high = glm::max(b.high, corner);
    }
    return b;
}
bool glows(const MaterialData& m) { return std::max({m.emissive.x, m.emissive.y, m.emissive.z}) > 0; }

// ---- What it may cost ------------------------------------------------------------------

void check_cost(const ModelData& m, const std::filesystem::path& folder)
{
    size_t placed = 0, lamps = 0;
    for (const Instance& i : m.instances) {
        const Primitive& p = m.primitives[i.primitive];
        placed += p.index_count / 3;
        if (glows(m.materials[p.material])) lamps += p.index_count / 3;
    }
    const size_t stored = m.indices.size() / 3;
    log_info("{} triangles stored, {} placed in {} objects, {} of them glow", stored, placed, m.instances.size(), lamps);
    if (stored > 1'500'000) problem("{} triangles stored", stored);
    if (placed > 12'000'000) problem("{} triangles placed", placed);
    if (lamps > 250'000) problem("{} glowing triangles", lamps);
    if (m.instances.size() > 60'000) problem("{} objects", m.instances.size());
    uintmax_t bytes = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder)) {
        if (!entry.is_regular_file()) continue;
        bytes += entry.file_size();
        if (entry.file_size() > 10'000'000) problem("{} has {} bytes", entry.path().filename().string(), entry.file_size());
    }
    log_info("{:.1f} MB of files", static_cast<double>(bytes) / 1e6);
    // 30 at first, for a quarter of walls and lamps. The four more are for what people leave on them: notices, prices, flags, litter.
    if (bytes > 34'000'000) problem("{} bytes of files", bytes);
}

// ---- Each part by itself ----------------------------------------------------------------

// Every mesh once, on the places of a grid, 40 m apart: what is stored once is checked once, however often it stands in the town.
// The grid has layers, because far from the origin numbers get coarser than the tenth of a millimetre that is asked for.
ModelData parts_of(const ModelData& m)
{
    ModelData parts;
    parts.vertices = m.vertices, parts.indices = m.indices, parts.primitives = m.primitives, parts.materials = m.materials;
    std::vector<bool> seen(m.meshes.size());
    for (const NodeData& node : m.nodes) {
        if (seen[node.mesh] || node.moving != kNoNode || node.skin != kNoSkin) continue;
        seen[node.mesh] = true;
        const size_t number = parts.nodes.size();
        const MeshRange& mesh = m.meshes[node.mesh];
        Bounds b;
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) b.low = glm::min(b.low, m.primitives[mesh.first_primitive + i].min), b.high = glm::max(b.high, m.primitives[mesh.first_primitive + i].max);
        const mat4 place = glm::translate(mat4(1), 40.0f * (vec3(number % 11, number / 11 % 11, number / 121) - 5.0f) - (b.low + b.high) / 2.0f);
        parts.nodes.push_back({.mesh = node.mesh, .first_instance = static_cast<uint32_t>(parts.instances.size()), .world = place});
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            if (!m.materials[m.primitives[mesh.first_primitive + i].material].sheltered) parts.instances.push_back({mesh.first_primitive + i, place});
        }
    }
    parts.meshes = m.meshes;
    return parts;
}

// ---- The streets --------------------------------------------------------------------------

// Only what is near the ways: the whole town is much more. A house at the border is there with some of its windows and without
// others, so what rays meet out there does not count.
constexpr float kNear = 12.0f, kLoaded = 26.0f;
bool close_to_ways(vec2 low, vec2 high, float within)
{
    return std::ranges::any_of(kWays, [&](const Way& way) {
        const vec2 a = glm::min(way.from, way.to) - within, b = glm::max(way.from, way.to) + within;
        return high.x > a.x && low.x < b.x && high.y > a.y && low.y < b.y;
    });
}
ModelData streets_of(const ModelData& m)
{
    ModelData near_ways;
    near_ways.vertices = m.vertices, near_ways.indices = m.indices, near_ways.primitives = m.primitives, near_ways.materials = m.materials;
    for (const Instance& instance : m.instances) {
        const Bounds b = bounds_of(m.primitives[instance.primitive], instance.world);
        if (close_to_ways({b.low.x, b.low.z}, {b.high.x, b.high.z}, kLoaded)) near_ways.instances.push_back(instance);
    }
    return near_ways;
}

// book-begin: free-way
// Whoever is 1.8 m tall and half a metre wide gets through: rays along the way, at the height of shins, hips, and heads.
void check_ways(const RayScene& scene)
{
    size_t blocked = 0;
    for (const Way& way : kWays) {
        const vec2 along = way.to - way.from, side = glm::normalize(vec2(-along.y, along.x));
        const float length = glm::length(along);
        for (const float height : {0.35f, 0.9f, 1.5f, 1.9f}) {
            for (int i = -4; i <= 4; ++i) {
                const vec2 from = way.from + side * (way.half * static_cast<float>(i) / 4);
                const RayHit hit = ray_nearest(scene, {from.x, height, from.y}, glm::normalize(vec3(along.x, 0, along.y)), 0, length);
                if (!hit.found) continue;
                blocked += height == 0.35f || i == 0;
                const vec2 at = from + along / length * hit.t;
                problem("{}: something stands in the way at ({:.2f}, {:.2f}, {:.2f}), of material {}", way.name, at.x, height, at.y, scene.model->primitives[scene.model->instances[ray_triangle(scene, hit).instance].primitive].material);
            }
        }
    }
    if (blocked == 0) log_info("all {} ways are free", std::size(kWays));
}
// book-end: free-way

// From the streets one sees fronts of things, or the sky.
void check_closed(const RayScene& scene)
{
    RayCount count;
    Rng rng(3);
    const WayOut sky = [](vec3 o, vec3 d) { return d.y > 0 || o.y + 60 * d.y > 0; };      // what is further off has been left out
    for (const Way& way : std::span(kWays).subspan(1)) {        // the lane has a check of its own
        for (int k = 0; k < 6; ++k) {
            const vec2 p = glm::mix(way.from, way.to, (static_cast<float>(k) + 0.5f) / 6);
            for (int i = 0; i < 9000; ++i) {
                const vec3 from(p.x, 1.6f, p.y), way_out = random_direction(rng);
                const RayHit hit = ray_nearest(scene, from, way_out, 0, 1e9f);
                const vec3 at = from + way_out * hit.t;
                if (!hit.found || close_to_ways({at.x, at.z}, {at.x, at.z}, kNear)) check_ray(scene, sky, from, way_out, count);
            }
        }
    }
    log_info("{} rays from the streets: {} leaks, {} backs", count.rays, count.leaks, count.backs);
}

// book-begin: seams
// The roads are laid in pieces, each with one of two pictures, either way round, the last one cut. Water knows nothing of that: where a puddle reaches the end of a piece,
// it goes on in the next. So: straight down on both sides of each end, all the way across. Is there water here and none there, at the same height?
constexpr float kBesideSeam = 0.03f;        // metres
constexpr float kMostTorn = 0.04f;          // so much of an end may have it: the edge of a puddle that happens to run along there
constexpr float kStillWater = 0.16f;        // as rough at most; damp stone has at least 0.32

struct Below {
    float height = -1e9f;
    bool water = false;
};
Below look_down(const RayScene& scene, vec2 at)
{
    const RayHit hit = ray_nearest(scene, {at.x, 0.05f, at.y}, {0, -1, 0}, 0, 0.5f);
    if (!hit.found) return {};
    const ModelData& m = *scene.model;
    const RayTriangle triangle = ray_triangle(scene, hit);
    const Primitive& p = m.primitives[m.instances[triangle.instance].primitive];
    const auto corner = [&](int i) { const ModelVertex& v = m.vertices[p.first_vertex + m.indices[triangle.first_index + i]]; return vec2(v.u, v.v); };
    const vec2 uv = corner(0) * (1 - hit.u - hit.v) + corner(1) * hit.u + corner(2) * hit.v;
    const MaterialData& material = m.materials[p.material];
    const float rough = material.roughness * (material.tex_metal_rough < 0 ? 1.0f : sample_texture(m.textures[static_cast<size_t>(material.tex_metal_rough)], uv.x, uv.y).y);
    return {0.05f - hit.t, rough < kStillWater};
}

void check_seams(const ModelData& m)
{
    // The ground alone: what lies on it hides no seam.
    ModelData ground;
    ground.vertices = m.vertices, ground.indices = m.indices, ground.primitives = m.primitives, ground.materials = m.materials, ground.textures = m.textures;
    for (const Instance& i : m.instances) if (const Bounds b = bounds_of(m.primitives[i.primitive], i.world); b.high.y < 0.02f && b.high.y > -0.2f) ground.instances.push_back(i);
    const RayScene scene = ray_scene_build(ground);
    size_t ends = 0, torn = 0;
    float worst = 0;
    for (const Instance& piece : ground.instances) {
        const Primitive& p = m.primitives[piece.primitive];
        if (!m.materials[p.material].name.starts_with("road ")) continue;
        for (const float end : {p.min.z, p.max.z}) {
            constexpr int kPlaces = 280;                    // one every 2 cm
            int differ = 0;
            for (int i = 0; i < kPlaces; ++i) {
                const float x = glm::mix(p.min.x, p.max.x, (static_cast<float>(i) + 0.5f) / kPlaces), out = end == p.min.z ? -kBesideSeam : kBesideSeam;
                const vec3 inside = piece.world * glm::vec4(x, 0, end - out, 1), outside = piece.world * glm::vec4(x, 0, end + out, 1);
                const Below here = look_down(scene, {inside.x, inside.z}), there = look_down(scene, {outside.x, outside.z});
                differ += here.water != there.water && std::abs(here.height - there.height) < 0.01f;
            }
            const float share = static_cast<float>(differ) / kPlaces;
            ++ends, worst = std::max(worst, share);
            if (share <= kMostTorn) continue;
            ++torn;
            const vec3 at = piece.world * glm::vec4((p.min.x + p.max.x) / 2, 0, end, 1);
            problem("a puddle ends in a straight line across {:.0f} % of the road at ({:.1f}, {:.1f})", 100 * share, at.x, at.z);
        }
    }
    log_info("{} ends of pieces of road, {} with a torn puddle; at most {:.1f} % of one", ends, torn, 100 * worst);
    if (ends < 20) problem("only {} ends of roads", ends);
}
// book-end: seams

// ---- No two alike --------------------------------------------------------------------------

// book-begin: twins
// What a walker remembers are signs, not walls. The signs that are lit from behind share one tall picture, the painted boards another.
// The same design may hang there as several meshes, on a wide board and on a narrow one. So: which part of the picture does it show, and
// how far is it to the next that shows the same?
constexpr float kTwinsApart = 30.0f;        // metres; from there the second is a stamp-sized light among many

// A number for what is written on it; -1: no sign.
int design(const ModelData& m, const NodeData& node)
{
    if (node.moving != kNoNode || node.skin != kNoSkin || node.world[3].y < 3.2f) return -1;       // those on the ground are parts of vending machines and stalls
    const MeshRange& mesh = m.meshes[node.mesh];
    for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
        const Primitive& p = m.primitives[mesh.first_primitive + i];
        const MaterialData& material = m.materials[p.material];
        const auto high = [&](int texture) { return texture < 0 ? 0 : m.textures[static_cast<size_t>(texture)].height; };
        const bool lit = high(material.tex_emissive) == 4096, painted = high(material.tex_base_color) == 2048 && material.tex_normal < 0;
        if (!lit && !painted) continue;
        vec2 low(1e9f), top(-1e9f);
        for (uint32_t v = p.first_vertex; v < p.first_vertex + p.vertex_count; ++v) {
            const vec2 uv(m.vertices[v].u, m.vertices[v].v);
            low = glm::min(low, uv), top = glm::max(top, uv);
        }
        const vec2 middle = (low + top) / 2.0f;     // no two designs have it in the same twelfth and sixteenth
        return (lit ? 0 : 1000) + 20 * static_cast<int>(middle.x * 12 + 0.25f) + static_cast<int>(middle.y * 16 + 0.25f);
    }
    return -1;
}

void check_twins(const ModelData& m)
{
    std::map<int, std::vector<vec3>> places;
    size_t signs = 0;
    for (const NodeData& node : m.nodes) if (const int what = design(m, node); what >= 0) places[what].push_back(node.world[3]), ++signs;
    float closest = 1e9f;
    for (const auto& [what, all] : places) {
        for (size_t i = 0; i < all.size(); ++i) {
            for (size_t k = i + 1; k < all.size(); ++k) {
                const float apart = glm::distance(all[i], all[k]);
                closest = std::min(closest, apart);
                if (apart < kTwinsApart) problem("the same {} at ({:.1f}, {:.1f}, {:.1f}) and ({:.1f}, {:.1f}, {:.1f}), only {:.1f} m apart", what < 1000 ? "sign" : "board", all[i].x, all[i].y, all[i].z, all[k].x, all[k].y, all[k].z, apart);
            }
        }
    }
    log_info("{} signs of {} kinds; two of a kind are at least {:.1f} m apart", signs, places.size(), closest);
    if (signs < 100) problem("only {} signs", signs);
}
// book-end: twins

// particles.txt says which material flickers with the loose contact of the noodle bar's sign, by its name. In the lane one sign has that
// material. In a town another may have it as well, and would fail in the same moment, streets away.
constexpr float kOneSign = 1.2f;            // metres from the contact to the farthest thing that belongs to it

void check_flicker(const ModelData& m, const std::filesystem::path& file)
{
    const ParticleLines lines = particles_of_model(file);
    if (lines.glows.empty()) problem("nothing flickers: there is no particles.txt beside the model, or none that says so");
    for (const GlowLine& glow : lines.glows) {
        size_t here = 0, elsewhere = 0;
        for (const Instance& instance : m.instances) {
            const Primitive& p = m.primitives[instance.primitive];
            if (m.materials[p.material].name != glow.material) continue;
            const Bounds b = bounds_of(p, instance.world);
            const bool beside = std::ranges::any_of(lines.sparks, [&](const SparkLine& s) { return s.kind == glow.follows && glm::distance(s.from, (b.low + b.high) / 2.0f) < kOneSign; });
            ++(beside ? here : elsewhere);
            if (!beside) problem("'{}' flickers at ({:.1f}, {:.1f}, {:.1f}) as well, far from every loose contact", glow.material, (b.low.x + b.high.x) / 2, (b.low.y + b.high.y) / 2, (b.low.z + b.high.z) / 2);
        }
        if (here == 0) problem("no '{}' where the contact is", glow.material);
        log_info("'{}' flickers in {} place(s)", glow.material, here + elsewhere);
    }
}

// ---- Small things ---------------------------------------------------------------------------

// book-begin: bare
// A street where people sell is full of paper, but not everywhere alike: many walls have none. No print hangs twice where one sees both. What stands on the
// pavement stands in nobody's way, cloth keeps an arm's length from every face, and three pieces of kerb stay free, for whoever wants to stop there.
constexpr float kPaperNear = 3.4f;          // metres from the middle of a front, along the wall
constexpr float kMostBare = 0.30f;          // so many of the fronts may have nothing on them or beside them
constexpr float kPrintsApart = 15.0f;
constexpr float kRoomToWalk = 0.30f, kFlagFromFace = 0.40f, kFlagReach = 0.47f;     // metres on each side of a way; how far a flag's cloth reaches out from its pole
constexpr float kKept[][4] = {{40.0f, 43.0f, -70.0f, -66.0f}, {33.0f, 36.0f, -88.0f, -84.0f}, {40.0f, 43.0f, -112.0f, -108.0f}};       // x from .. to, z from .. to (tools/town/small.cpp)

// Every notice in the town: which of the prints it shows, told from the part of the sheet that lies on it, and where it hangs.
std::vector<std::vector<vec3>> notices_of(const ModelData& m)
{
    std::vector<std::vector<vec3>> places(36);
    for (const Instance& instance : m.instances) {
        const Primitive& p = m.primitives[instance.primitive];
        const MaterialData& material = m.materials[p.material];
        if (!material.name.starts_with("prints") || material.tex_base_color < 0) continue;
        for (uint32_t i = 0; i < p.index_count; i += 3) {
            vec2 uv(0);
            vec3 at(0);
            for (uint32_t k = 0; k < 3; ++k) {
                const ModelVertex& v = m.vertices[p.first_vertex + m.indices[p.first_index + i + k]];
                uv += vec2(v.u, v.v) / 3.0f, at += v.position / 3.0f;
            }
            const int column = static_cast<int>(uv.x * 2048 / 170), row = static_cast<int>(uv.y * 1024 / 241);
            if (column > 11 || row > 2) continue;           // a sticker, a slip, a scrap
            std::vector<vec3>& all = places[static_cast<size_t>(column + 12 * row)];
            const vec3 here = instance.world * glm::vec4(at, 1);
            if (std::ranges::none_of(all, [&](const vec3& q) { return glm::distance(here, q) < 0.6f; })) all.push_back(here);
        }
    }
    return places;
}

void check_small_things(const ModelData& m, const std::filesystem::path& folder)
{
    std::vector<PeopleWay> ways;
    if (!ways_of_people(folder / "people.txt", ways) || ways.empty()) problem("people.txt cannot be read");
    std::vector<vec3> paper;
    size_t shops = 0, bare = 0, all = 0;
    const auto nearest = [&](vec3 p) { float best = 1e9f; for (const PeopleWay& way : ways) best = std::min(best, distance_to(way, {p.x, p.z})); return best; };
    for (const NodeData& node : m.nodes) {
        if (node.name == "small things") paper.push_back(node.world[3]);
        const bool flag = node.name == "flag pole", bicycle = node.name == "bicycle";
        if (!flag && !bicycle && node.name != "signboard") continue;
        ++all;
        const vec3 p = node.world[3], along(node.world[0]);
        if (std::ranges::any_of(kKept, [&](const auto& k) { return p.x > k[0] && p.x < k[1] && p.z > k[2] && p.z < k[3]; })) problem("a {} stands on a kerb that is to stay free, at ({:.1f}, {:.1f})", node.name, p.x, p.z);
        float room = nearest(p);
        if (bicycle) room = std::min({room, nearest(p + 0.55f * along), nearest(p - 0.55f * along)});       // it is long
        if (room < kRoomToWalk) problem("a {} at ({:.1f}, {:.1f}) stands where somebody stands or walks", node.name, p.x, p.z);
        if (flag && std::min(nearest(p + kFlagReach * along), nearest(p + 0.5f * kFlagReach * along)) < kFlagFromFace) problem("the flag at ({:.1f}, {:.1f}) would wave in somebody's face", p.x, p.z);
    }
    for (const NodeData& node : m.nodes) {
        if (node.name != "front") continue;
        ++shops;
        const vec3 p = node.world[3];
        bare += std::ranges::none_of(paper, [&](const vec3& q) { return glm::distance(p, q) < kPaperNear; });
    }
    if (static_cast<float>(bare) > kMostBare * static_cast<float>(shops)) problem("{} of {} fronts are bare", bare, shops);
    size_t notices = 0;
    float closest = 1e9f;
    for (const std::vector<vec3>& same : notices_of(m)) {
        notices += same.size();
        for (size_t i = 0; i < same.size(); ++i) for (size_t k = i + 1; k < same.size(); ++k) {
            const float apart = glm::distance(same[i], same[k]);
            closest = std::min(closest, apart);
            if (apart < kPrintsApart) problem("the same print at ({:.1f}, {:.1f}, {:.1f}) and ({:.1f}, {:.1f}, {:.1f}), only {:.1f} m apart", same[i].x, same[i].y, same[i].z, same[k].x, same[k].y, same[k].z, apart);
        }
    }
    log_info("{} notices, the same print never closer than {:.1f} m; {} of {} fronts are bare; {} flags, boards and bicycles", notices, closest, bare, shops, all);
}
// book-end: bare

// ---- Damage for --catch ----------------------------------------------------------------------

bool damage(ModelData& m, const std::string& what)
{
    if (what == "texture") {
        m.textures[0].width -= 1;
    } else if (what == "bare") {            // somebody has cleaned the long street
        std::erase_if(m.nodes, [](const NodeData& node) { return node.name == "small things" && node.world[3].x > 30; });
    } else if (what == "kerb" || what == "way" || what == "face") {     // a bicycle where nothing may stand, one where somebody looks at fruit, a flag beside them
        const auto one = std::ranges::find_if(m.nodes, [&](const NodeData& node) { return node.name == (what == "face" ? "flag pole" : "bicycle"); });
        if (one == m.nodes.end()) return false;
        NodeData again = *one;
        const vec3 along(again.world[0]);
        again.world[3] = what == "kerb" ? glm::vec4(41.8f, 0.112f, -68, 1) : glm::vec4(vec3(34.38f, 0.112f, -58.0f) - (what == "face" ? 0.8f : 0.0f) * along, 1);
        m.nodes.push_back(again);
    } else if (what == "prints") {          // the papers of one front hang at the next one as well
        const auto one = std::ranges::find_if(m.nodes, [&](const NodeData& node) { return node.name == "small things" && node.world[3].x > 30; });
        if (one == m.nodes.end()) return false;
        const MeshRange& mesh = m.meshes[one->mesh];
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) m.instances.push_back({mesh.first_primitive + i, glm::translate(mat4(1), vec3(0, 0, 6)) * one->world});
    } else if (what == "blank") {           // signs that one can read by night only
        signs_go_blank(m);
    } else if (what == "lids") {            // awnings that let no light through
        cloth_lets_through(m, {"awning"}, 0);
    } else if (what == "lamp") {
        for (MaterialData& material : m.materials) material.emissive *= 3.0f;
    } else if (what == "inside_out") {      // a piece of the long street's road
        const auto piece = std::ranges::find_if(m.instances, [&](const Instance& i) {
            const Bounds b = bounds_of(m.primitives[i.primitive], i.world);
            return std::abs(b.high.y) < 0.01f && std::abs(b.low.y) < 0.01f && b.low.x < 38 && b.high.x > 38 && b.low.z < -60 && b.high.z > -60;
        });
        if (piece == m.instances.end()) return false;
        const Primitive& p = m.primitives[piece->primitive];
        for (uint32_t i = p.first_index; i < p.first_index + p.index_count; i += 3) std::swap(m.indices[i + 1], m.indices[i + 2]);
    } else if (what == "coplanar") {        // one part has a triangle twice
        Primitive& p = m.primitives[m.instances[m.instances.size() / 2].primitive];
        const uint32_t first = static_cast<uint32_t>(m.indices.size());
        for (uint32_t i = 0; i < p.index_count; ++i) m.indices.push_back(m.indices[p.first_index + i]);
        for (uint32_t i = 0; i < 3; ++i) m.indices.push_back(m.indices[p.first_index + i]);
        p.first_index = first, p.index_count += 3;
    } else if (what == "leak") {            // there is no ground in the long street
        std::erase_if(m.instances, [&](const Instance& i) { const Bounds b = bounds_of(m.primitives[i.primitive], i.world); return b.high.y < 0.01f && b.high.y > -0.2f && b.high.x > 35; });
        m.nodes.clear();
    } else if (what == "blocked") {         // a stall has been put down in the road
        Instance crate = m.instances.front();
        crate.world = glm::translate(mat4(1), vec3(38, 0.5f, -60)) * glm::scale(mat4(1), vec3(0.2f));
        ModelVertex v{};
        const uint32_t first = static_cast<uint32_t>(m.vertices.size()), index = static_cast<uint32_t>(m.indices.size());
        for (const vec3 p : {vec3(-9, -4, 0), vec3(9, -4, 0), vec3(9, 9, 0), vec3(-9, 9, 0)}) v.position = p, m.vertices.push_back(v);
        m.indices.insert(m.indices.end(), {0, 1, 2, 0, 2, 3});
        m.primitives.push_back({index, 6, first, 4, 0, {-9, -4, 0}, {9, 9, 0}});
        crate.primitive = static_cast<uint32_t>(m.primitives.size() - 1);
        m.instances.push_back(crate);
    } else if (what == "twins") {           // one sign more, across the street from itself
        const auto one = std::ranges::find_if(m.nodes, [&](const NodeData& node) { return design(m, node) >= 0; });
        if (one == m.nodes.end()) return false;
        NodeData again = *one;
        again.world[3].x += 8;
        m.nodes.push_back(again);
    } else if (what == "flicker") {         // the red of the gate gets the name of the bar's gold
        const auto red = std::ranges::find_if(m.materials, [](const MaterialData& one) { return one.name == "glow coral"; });
        if (red == m.materials.end()) return false;
        red->name = "glow gold";
    } else if (what == "seam") {            // one of the two pictures of the roads begins 2 m further on
        const auto road = std::ranges::find_if(m.materials, [](const MaterialData& one) { return one.name == "road b"; });
        if (road == m.materials.end() || road->tex_metal_rough < 0) return false;
        TextureData& t = m.textures[static_cast<size_t>(road->tex_metal_rough)];
        std::rotate(t.rgba.begin(), t.rgba.begin() + static_cast<std::ptrdiff_t>(t.height * 2 / 11) * t.width * 4, t.rgba.end());
    } else if (what == "heavy") {           // everything is there three times
        const std::vector<Instance> once = m.instances;
        for (int i = 0; i < 2; ++i) m.instances.insert(m.instances.end(), once.begin(), once.end());
    } else {
        return false;
    }
    return true;
}

}   // namespace

int main(int argc, char** argv)
{
    const std::string catch_what = argc == 4 && std::string(argv[2]) == "--catch" ? argv[3] : "";
    const bool follow = argc == 5 && std::string(argv[2]) == "--ray";
    if (argc != 2 && catch_what.empty() && !follow) {
        log_error("usage: check_town <town.gltf> [--catch texture|lamp|inside_out|coplanar|leak|blocked|twins|flicker|heavy|lids|seam|blank|bare|kerb|way|face|prints]");
        return 2;
    }
    const std::filesystem::path file = argv[1], folder = file.parent_path();
    ModelData model;
    if (!load_quietly(file, "town_check" + (catch_what.empty() ? "" : "_" + catch_what) + ".log", model)) return 1;
    if (!catch_what.empty() && !damage(model, catch_what)) return 2;

    if (follow) {
        vec3 from, to;
        if (std::sscanf(argv[3], "%f,%f,%f", &from.x, &from.y, &from.z) != 3 || std::sscanf(argv[4], "%f,%f,%f", &to.x, &to.y, &to.z) != 3) return 2;
        const ModelData streets = streets_of(model);
        const RayScene scene = ray_scene_build(streets);
        std::vector<RayHit> hits;
        ray_all(scene, from, glm::normalize(to - from), 0, glm::distance(from, to) + 0.01f, hits);
        std::ranges::sort(hits, {}, &RayHit::t);
        for (const RayHit& hit : hits) {
            const vec3 p = from + glm::normalize(to - from) * hit.t;
            const uint32_t instance = ray_triangle(scene, hit).instance;
            log_info("{:7.3f} m: ({:.3f}, {:.3f}, {:.3f}) {} of material {}", hit.t, p.x, p.y, p.z, hit.front ? "front" : "back", streets.primitives[streets.instances[instance].primitive].material);
        }
        return 0;
    }
    const bool all = catch_what.empty();
    const auto asks = [&](std::initializer_list<const char*> about) { return all || std::ranges::any_of(about, [&](const char* one) { return catch_what == one; }); };
    if (asks({"heavy"})) check_cost(model, folder);
    if (asks({"texture", "lamp"})) check_materials(model, 32.0f);
    if (asks({"blank"})) check_signs(model);
    if (asks({"bare", "kerb", "way", "face", "prints"})) check_small_things(model, folder);
    if (asks({"lids"})) check_cloth(model, {"awning ", "washing ", "cloth white", "cloth blue", "cloth signs", "canopy "}, {"tarpaulin", "sack", "raincoat", "trousers", "suit"});
    if (asks({"twins"})) check_twins(model);
    if (asks({"flicker"})) check_flicker(model, argv[1]);
    if (asks({"seam"})) check_seams(model);
    if (asks({"inside_out", "leak", "blocked"})) {
        const ModelData streets = streets_of(model);
        const RayScene scene = ray_scene_build(streets);
        log_info("{} triangles near the streets", scene.triangles.size());
        check_ways(scene);
        check_closed(scene);
        if (all) {
            const SceneLimits limits = {{-60, 0.1f, -200}, {100, 45, 30}, 0, 32.0f, 0, 11.0f};
            check_poses(scene, folder / "poses.txt", limits);
            for (const char* flight : {"flight.txt", "walk.txt"}) check_flight(scene, folder / flight, limits);
        }
    }
    if (asks({"coplanar"})) {
        const ModelData parts = parts_of(model);
        check_overlaps(ray_scene_build(parts), true);
    }
    if (!catch_what.empty()) {
        log_info("{}: {}", catch_what, problems() ? "noticed" : "NOT NOTICED");
        return problems() ? 0 : 1;
    }
    log_info("{} problems", problems());
    return problems() ? 1 : 0;
}
