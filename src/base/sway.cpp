#include "base/sway.h"

#include "base/compute.h"
#include "base/layouts.h"
#include "base/log.h"
#include "base/model.h"
#include "base/share_work.h"
#include "base/unwatched.h"
#include "base/vk_util.h"
#include "base/wind.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <numeric>
#include <utility>

namespace {

uint32_t scrambled(uint32_t x, uint32_t y, uint32_t z)
{
    uint32_t h = x * 0x8da6b343u ^ y * 0xd8163841u ^ z * 0xcb1ab31fu;
    h = (h ^ (h >> 13)) * 0x5bd1e995u;
    return h ^ (h >> 15);
}

float chance(glm::vec2 p, uint32_t seed)
{
    const glm::vec2 cell = glm::floor(p), f = p - cell, s = f * f * f * (f * (f * 6.0f - 15.0f) + 10.0f);
    const auto x = static_cast<uint32_t>(static_cast<int32_t>(cell.x)), y = static_cast<uint32_t>(static_cast<int32_t>(cell.y));
    const auto corner = [&](uint32_t i, uint32_t j) { return static_cast<float>(scrambled(x + i, y + j, seed) & 0xffffff) / 8388607.5f - 1; };
    return glm::mix(glm::mix(corner(0, 0), corner(1, 0), s.x), glm::mix(corner(0, 1), corner(1, 1), s.x), s.y);
}

// The first two of the three numbers of chance3 in gust.slang.
glm::vec2 chance3(glm::vec3 p)
{
    const glm::vec3 cell = glm::floor(p), f = p - cell, s = f * f * f * (f * (f * 6.0f - 15.0f) + 10.0f);
    const glm::uvec3 at(glm::ivec3{cell});
    glm::vec2 sum(0);
    for (uint32_t i = 0; i < 8; ++i) {
        const glm::uvec3 o(i & 1, (i >> 1) & 1, i >> 2);
        const uint32_t h = scrambled(at.x + o.x, at.y + o.y, at.z + o.z);
        const glm::vec3 share = glm::mix(1.0f - s, s, glm::vec3(o));
        sum += share.x * share.y * share.z * (glm::vec2(h & 0x3ff, (h >> 10) & 0x3ff) / 511.5f - 1.0f);
    }
    return sum;
}

constexpr float kGustSpeed = 6.5f, kFrontsApart = 42.0f;
constexpr uint32_t kFew = 16;
uint32_t way_word(const BendJob& job) { return job.first_way | job.hand << kHandShift; }
constexpr float kMostLean = 1.8f;       // of grass: all shares of lean_at and tremble_at together, in both directions

}   // namespace

// Between houses the gusts come again every 24 seconds, so there the clock has to begin anew at the end of such a round.
float wind_clock(double clock, bool street) { return static_cast<float>(std::fmod(std::max(clock, 0.0), street ? 170 * 24.0 : 4096.0)); }

// book-begin: which-wind
// Flags in a street follow the steam beside them; where grass or trees bend, everything follows the wind of the land.
Wind wind_of_scene(glm::vec2 street_gust, bool land, float strength, uint32_t mistake)
{
    if (land || street_gust == glm::vec2(0) || mistake == kBreakOtherGust) return {.strength = strength};
    return {.way = glm::normalize(street_gust), .strength = strength, .street = 1};
}
// book-end: which-wind

float gust_at(const Wind& wind, glm::vec2 place, float clock)
{
    if (wind.street > 0) return glm::length(wind_at({0, 1}, std::fmod(clock + 24.0f, 24.0f), place.y));
    const float along = glm::dot(place, wind.way) - kGustSpeed * clock, across = wind.way.x * place.y - wind.way.y * place.x;
    const float since = -along / kFrontsApart + 0.75f * chance({along / 75, across / 34}, 1) + 0.12f * chance({along / 14, across / 11}, 2), behind = since - std::floor(since);
    const float strong = std::clamp(0.68f + 0.75f * chance({along / 58, across / 47}, 6), 0.0f, 1.0f);
    return strong * glm::smoothstep(0.0f, 0.16f, behind) * (1 - glm::smoothstep(0.24f, 1.0f, behind));
}

float swing_at(const Wind& wind, glm::vec2 place, float clock, float hertz, float damping)
{
    const float swings = 6.2831853f * hertz, apart = 0.16f / hertz;
    float sum = 0, all = 0;
    for (int i = 0; i < 16; ++i) {
        const float ago = (static_cast<float>(i) + 0.5f) * apart, share = std::exp(-damping * swings * ago) * std::sin(swings * ago);
        sum += share * gust_at(wind, place, clock - ago);
        all += share;
    }
    return sum / all;
}

glm::vec2 lean_at(const Wind& wind, glm::vec2 place, float clock, float ripples, bool hangs)
{
    const float gust = hangs ? swing_at(wind, place, clock, kClothHertz, kClothDamping) : ripples > 0 ? gust_at(wind, place, clock) : swing_at(wind, place, clock, kTrunkHertz, kTrunkDamping);
    const glm::vec2 beside(-wind.way.y, wind.way.x);
    const float along = glm::dot(place, wind.way) - 0.62f * kGustSpeed * clock, across = glm::dot(place, beside);
    const float wave = chance({along / 3.1f, across / 6.5f}, 3), aside = chance({along / 5.3f, across / 4.1f}, 4);
    const float rocks = std::sin(2.1f * clock + 40 * chance(place / 9.0f, 5));
    const float with = 0.08f + 0.95f * gust + (ripples > 0 ? ripples * (0.09f + 0.26f * gust) * wave : (0.03f + 0.08f * gust) * rocks);
    return wind.strength * (with * wind.way + (0.05f + 0.14f * gust) * (ripples > 0 ? ripples * aside : 0.5f * rocks * aside) * beside);
}

glm::vec2 tremble_at(const Wind& wind, glm::vec2 place, float clock, float ripples)
{
    const glm::vec2 slow = chance3({place * 0.9f, clock * 0.9f}), quick = chance3({place * 2.3f + 17.0f, clock * 2.7f});
    return wind.strength * ripples * (0.13f * slow + 0.06f * quick);
}

std::vector<uint8_t> wind_hands(const ModelData& data)
{
    std::vector<uint8_t> hands(data.meshes.size(), 0);
    uint32_t next = 0;
    for (size_t m = 0; m < hands.size(); ++m) if (bends(data.meshes[m].windy)) hands[m] = static_cast<uint8_t>(1 + next++ % (kHands - 1));
    return hands;
}

// book-begin: how-often
WindPace wind_pace(float away, bool noticed)
{
    return {.every = !noticed ? kSeldomest : away < kOftenWithin ? 2u : away < kSometimesWithin ? 4u : kSeldomest, .share = 1 - glm::smoothstep(kDiesDownFrom, kOnlyLeansFrom, away)};
}

std::vector<uint32_t> wind_phases(std::span<const uint32_t> triangles, std::span<const uint32_t> every)
{
    std::vector<uint32_t> phases(triangles.size(), 0), order(triangles.size());
    std::iota(order.begin(), order.end(), 0u);
    std::ranges::stable_sort(order, std::greater<>(), [&](uint32_t h) { return triangles[h]; });       // the largest first, each to where there is least
    uint64_t load[kSeldomest] = {};
    for (const uint32_t h : order) {
        uint64_t least = UINT64_MAX;
        for (uint32_t phase = 0; phase < every[h]; ++phase) {
            uint64_t most = 0;
            for (uint32_t f = phase; f < kSeldomest; f += every[h]) most = std::max(most, load[f]);
            if (most < least) least = most, phases[h] = phase;
        }
        for (uint32_t f = phases[h]; f < kSeldomest; f += every[h]) load[f] += triangles[h];
    }
    return phases;
}

void sway_choose(Sway& sway, const SwayTables& tables, const Onlooker* who, float strength, float now, bool still, bool all)
{
    const size_t count = tables.hand_triangles.size();
    sway.hands.resize(count);
    std::vector<uint32_t> every(count, kSeldomest), triangles = tables.hand_triangles;
    for (Sway::Hand& hand : sway.hands) hand.share = 0;
    for (const BendPlace& place : tables.bend_places) {
        const WindPace pace = who ? wind_pace(glm::distance(who->place, glm::clamp(who->place, place.min, place.max)), could_notice(*who, place.min, place.max)) : wind_pace(0, true);
        every[place.hand] = std::min(every[place.hand], pace.every), sway.hands[place.hand].share = std::max(sway.hands[place.hand].share, pace.share);
    }
    for (size_t h = 0; h < count; ++h) if (sway.hands[h].share <= 0) triangles[h] = 0;
    const std::vector<uint32_t> phases = wind_phases(triangles, every);
    ++sway.frames;
    sway.turns = 0;
    for (size_t h = 1; h < count; ++h) {
        Sway::Hand& hand = sway.hands[h];
        const float blows = strength * hand.share;
        const bool as_it_should = hand.blows == blows && (blows == 0 || hand.clock == now);        // where no wind blows it is always the same
        if (as_it_should || !(all || still || (sway.frames + phases[h]) % every[h] == 0)) continue;
        sway.turns |= 1u << h;
        hand.clock = now, hand.blows = blows;
    }
}
// book-end: how-often

// book-begin: leaf-corners
// Which corner of its leaf each vertex is, counted from the end of the stalk. A leaf is a run of vertices that no triangle leaves. One that is too small to have a tip belongs to the one before it.
std::vector<uint32_t> leaf_corners(const ModelData& data, const Primitive& p)
{
    std::vector<uint32_t> farthest(p.vertex_count);
    std::iota(farthest.begin(), farthest.end(), 0u);
    for (uint32_t i = p.first_index; i < p.first_index + p.index_count; i += 3) {
        const auto [low, high] = std::minmax({data.indices[i], data.indices[i + 1], data.indices[i + 2]});
        farthest[low] = std::max(farthest[low], high);
    }
    std::vector<uint32_t> corners(p.vertex_count, 0);
    uint32_t begins = 0, ends = p.vertex_count > 0 ? farthest[0] : 0;
    for (uint32_t v = 1; v < p.vertex_count; ++v) {
        if (v > ends && v >= begins + 2 && v + 1 < p.vertex_count) begins = v;
        ends = std::max(ends, farthest[v]);
        corners[v] = v - begins;
    }
    return corners;
}
// book-end: leaf-corners

float sway_ripples(const ModelData& data, const MeshRange& mesh, float sways)
{
    // Waves in the grass are three metres long. What is larger than that takes their mean, which is none.
    float wide = 0, high = 0;
    for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
        const Primitive& p = data.primitives[mesh.first_primitive + i];
        wide = std::max(wide, p.max.x - p.min.x), high = std::max(high, p.max.y);
    }
    const bool grass = high < 2.5f && sways > 0.2f;
    return grass ? std::clamp(1.3f - wide / 6.0f, 0.02f, 1.0f) : 0.0f;
}

SwayTables sway_tables(const ModelData& data, const PackedVertices& packed)
{
    SwayTables t;
    std::vector<uint32_t> times(data.meshes.size(), 0);
    for (size_t n = 0; n < data.nodes.size(); ++n) {
        const NodeData& node = data.nodes[n];
        const MeshRange& mesh = data.meshes[node.mesh];
        ++times[node.mesh];
        if (node.sways <= 0) continue;
        t.places.push_back({.place = {node.world[3].x, node.world[3].z},
                            .sways = node.sways,
                            .ripples = sway_ripples(data, mesh, node.sways),
                            .up = glm::vec3(node.world[1]),
                            .parts = mesh.primitive_count,
                            .instance = node.first_instance,
                            .listed = static_cast<uint32_t>(n)});
    }
    t.trembles = std::ranges::none_of(data.meshes, [](const MeshRange& mesh) { return mesh.windy == Windy::Blades; });
    t.land = std::ranges::any_of(data.meshes, [](const MeshRange& mesh) { return mesh.windy != Windy::No; });
    const std::vector<uint8_t> hands = wind_hands(data);
    t.hand_triangles.assign(1 + (hands.empty() ? 0 : *std::ranges::max_element(hands)), 0);
    for (size_t m = 0; m < data.meshes.size(); ++m) {
        const MeshRange& mesh = data.meshes[m];
        if (!bends(mesh.windy) || times[m] == 0) continue;
        float height = 0, reach = 0;
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            const Primitive& p = data.primitives[mesh.first_primitive + i];
            height = std::max(height, p.max.y), reach = std::max({reach, p.max.x, -p.min.x, p.max.z, -p.min.z});
        }
        const auto stands = std::ranges::find(data.nodes, static_cast<uint32_t>(m), &NodeData::mesh);
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            const Primitive& p = data.primitives[mesh.first_primitive + i];
            const PackedPart& at = packed.parts[mesh.first_primitive + i];
            t.jobs.push_back({.count = p.vertex_count,
                              .first_rest = t.bent_vertices,
                              .first_way = t.bent_vertices,
                              .first_vertex = p.first_vertex,
                              .first_attribute = at.first_attribute,
                              .attribute_words = at.attribute_words(),
                              .height = std::max(height, 0.1f),
                              .reach = mesh.windy == Windy::Blades ? 0.0f : std::max(reach, 0.1f),
                              .leaves = mesh.windy == Windy::Tree && data.materials[p.material].double_sided && data.materials[p.material].tex_normal < 0 ? 1u : 0u,
                              .place = {stands->world[3].x, stands->world[3].z},
                              .turned = std::atan2(-stands->world[0].z, stands->world[0].x),
                              .alone = times[m] == 1,
                              .few = times[m] <= kFew,
                              .hand = hands[m]});
            t.bent_vertices += p.vertex_count, t.hand_triangles[hands[m]] += p.index_count / 3;
        }
    }
    for (const NodeData& node : data.nodes) {
        const MeshRange& mesh = data.meshes[node.mesh];
        if (!bends(mesh.windy)) continue;
        if (node.reserved != 0) {               // for something that comes later (comings.h), and nobody knows where to: it may be close by at any time
            t.bend_places.push_back({glm::vec3(-1e30f), glm::vec3(1e30f), hands[node.mesh]});
            continue;
        }
        BendPlace place = {glm::vec3(1e30f), glm::vec3(-1e30f), hands[node.mesh]};
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            const Primitive& p = data.primitives[mesh.first_primitive + i];
            glm::vec3 min, max;
            world_box(node.world, p.min, p.max, min, max);
            place.min = glm::min(place.min, min), place.max = glm::max(place.max, max);
        }
        const glm::vec3 reach(sway_reach(node.sways, place.max.y - place.min.y));
        place.min -= reach, place.max += reach;
        t.bend_places.push_back(place);
    }
    // As they are now, they rest: position, normal and tangent, which the vertices on the card have in the same form.
    t.rest.resize(size_t{t.bent_vertices} * kBendRestWords);
    share_work(static_cast<uint32_t>(t.jobs.size()), work_threads(), [&](uint32_t n) {
        const BendJob& j = t.jobs[n];
        for (uint32_t v = 0; v < j.count; ++v) {
            uint32_t* to = &t.rest[size_t{j.first_rest + v} * kBendRestWords];
            std::copy_n(&packed.words[size_t{j.first_vertex + v} * 3], 3, to);
            std::copy_n(&packed.words[size_t{j.first_attribute} + size_t{j.attribute_words} * v], 2, to + 3);
        }
        if (j.leaves == 0) return;
        const std::vector<uint32_t> corners = leaf_corners(data, *std::ranges::find_if(data.primitives, [&](const Primitive& p) { return p.first_vertex == j.first_vertex && p.vertex_count == j.count; }));
        for (uint32_t v = 0; v < j.count; ++v) t.rest[size_t{j.first_rest + v} * kBendRestWords + 4] = corners[v];
    });
    std::vector<uint32_t> first_job(data.meshes.size(), kNoWay);
    uint32_t job = 0;
    for (size_t m = 0; m < data.meshes.size(); ++m) if (bends(data.meshes[m].windy) && times[m] > 0) first_job[m] = job, job += data.meshes[m].primitive_count;
    for (const NodeData& node : data.nodes) {
        if (node.sways <= 0) continue;
        for (uint32_t i = 0; i < data.meshes[node.mesh].primitive_count; ++i) t.first_way.push_back(first_job[node.mesh] == kNoWay ? kNoWay : way_word(t.jobs[first_job[node.mesh] + i]));
    }
    return t;
}

// book-begin: sway-problem
std::string sway_problem(const ModelData& data, const PackedVertices& packed, const SwayTables& t)
{
    const size_t last = data.instances.size() - data.moving_instances, first = last - data.swaying_instances;
    size_t next = first;
    for (size_t i = 0; i < t.places.size(); ++i) {
        const SwayPlace& p = t.places[i];
        const auto bad = [&](const char* what) { return std::format("swaying object {}: {}", i, what); };
        if (p.listed >= data.nodes.size() || p.instance >= last) return bad("is not one that sways");
        const NodeData& node = data.nodes[p.listed];
        if (node.first_instance != p.instance || p.parts != data.meshes[node.mesh].primitive_count) return bad("points at another object");
        if (p.instance != next) return bad("is out of order");          // so none is changed twice, and none that stands still
        next += p.parts;
        if (!(glm::dot(p.up, p.up) > 1e-12f && glm::dot(p.up, p.up) < 1e12f) || !(std::abs(p.place.x) + std::abs(p.place.y) < 1e6f)) return bad("impossible numbers");
        if (!(p.sways > 0 && p.sways <= kMostSway) || !(p.ripples >= 0 && p.ripples <= 1)) return bad("gives way impossibly far");
    }
    if (next != last || t.first_way.size() != data.swaying_instances) return "objects that sway are missing";
    for (size_t i = 0; i < t.first_way.size(); ++i) {
        const Primitive& p = data.primitives[data.instances[first + i].primitive];
        const auto job = std::ranges::find_if(t.jobs, [&](const BendJob& j) { return j.first_vertex == p.first_vertex && j.count == p.vertex_count; });
        if (t.first_way[i] != (job == t.jobs.end() ? kNoWay : way_word(*job))) return "the ways of another mesh";
    }
    if (t.rest.size() != size_t{t.bent_vertices} * kBendRestWords) return "resting vertices are missing";
    std::vector<uint8_t> taken(data.primitives.size(), 0);
    uint32_t rest = 0;
    for (size_t i = 0; i < t.jobs.size(); ++i) {
        const BendJob& j = t.jobs[i];
        const auto bad = [&](const char* what) { return std::format("part {} that is bent: {}", i, what); };
        const auto p = std::ranges::find_if(data.primitives, [&](const Primitive& one) { return one.first_vertex == j.first_vertex && one.vertex_count == j.count; });
        if (p == data.primitives.end() || j.count == 0) return bad("belongs to no mesh");
        const auto number = static_cast<size_t>(p - data.primitives.begin());
        const PackedPart& at = packed.parts[number];
        if (std::exchange(taken[number], uint8_t{1})) return bad("two jobs write the same vertices");
        if (j.first_attribute != at.first_attribute || j.attribute_words != at.attribute_words()) return bad("it would write into other vertices");
        if (j.first_rest != rest || j.first_way != rest || uint64_t{rest} + j.count >= (1u << kHandShift)) return bad("its resting vertices are those of another");
        if (j.hand == 0 || j.hand >= kHands || j.hand >= t.hand_triangles.size()) return bad("it is never its turn");
        // A leaf asks for the end of its stalk and for its tip, in front of it or behind it: both must be there.
        for (uint32_t v = 0; j.leaves != 0 && v < j.count; ++v) {
            const uint32_t corner = t.rest[size_t{j.first_rest + v} * kBendRestWords + 4];
            if (corner > v || v - corner + 1 >= j.count) return bad("a leaf that begins outside of it");
        }
        rest += j.count;
        if (!(j.height > 0 && j.height < 1e4f && j.reach >= 0 && j.reach < 1e4f)) return bad("an impossible size");
    }
    if (rest != t.bent_vertices) return "resting vertices nobody asks for";
    // Vertices that are written belong to one part alone.
    for (size_t a = 0; a < data.primitives.size(); ++a) {
        if (!taken[a]) continue;
        const Primitive& p = data.primitives[a];
        for (size_t b = 0; b < data.primitives.size(); ++b) {
            const Primitive& o = data.primitives[b];
            if (a != b && o.vertex_count > 0 && o.first_vertex < p.first_vertex + p.vertex_count && p.first_vertex < o.first_vertex + o.vertex_count) return "vertices of another part would be bent";
        }
    }
    return {};
}
// book-end: sway-problem

BendPush bend_push(const BendJob& j, const Wind& wind, float clock)
{
    // One that stands alone feels the gust that is there. A few that share a mesh feel that of the first of them, the one the
    // file names first. What very many share cannot: it gets a middling one, and the rest is done by leaning.
    const float gust = j.few ? gust_at(wind, j.place, clock) : 0.3f, c = std::cos(j.turned), s = std::sin(j.turned);
    const glm::vec2 blows = j.alone ? wind.way * (wind.strength * (0.15f + swing_at(wind, j.place, clock, kTrunkHertz, kTrunkDamping))) : glm::vec2(0);
    return {.count = j.count, .first_rest = j.first_rest, .first_way = j.first_way, .first_vertex = j.first_vertex, .first_attribute = j.first_attribute,
            .attribute_words = j.attribute_words, .wind = {c * blows.x - s * blows.y, s * blows.x + c * blows.y}, .gust = gust, .strength = wind.strength,
            .height = j.height, .reach = j.reach, .clock = clock, .leaves = j.leaves, .swing = j.few ? swing_at(wind, j.place, clock, kBoughHertz, kBoughDamping) : 0.3f};
}

float sway_reach(float sways, float high) { return kMostLean * sways * high + 0.02f * high + 0.45f; }

// ---- On the GPU --------------------------------------------------------------------

bool sway_create(Gpu& gpu, const SwayTables& tables, Sway& out)
{
    if (tables.places.empty()) return true;
    const VkBufferUsageFlags shader = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    if (!buffer_create_with_data(gpu, shader, tables.places.data(), tables.places.size() * sizeof(SwayPlace), out.places) ||
        (!tables.rest.empty() && !buffer_create_with_data(gpu, shader, tables.rest.data(), tables.rest.size() * sizeof(uint32_t), out.rest))) {
        return false;
    }
    out.count = static_cast<uint32_t>(tables.places.size());
    return pipeline_layout_create(gpu, {}, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(LeanPush), out.lean_layout) &&
           pipeline_layout_create(gpu, {}, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(BendPush), out.bend_layout) && compute_pipeline_create(gpu, "sway.spv", "cs_lean", out.lean_layout, out.lean) &&
           (tables.jobs.empty() || compute_pipeline_create(gpu, "bend.spv", "cs_bend", out.bend_layout, out.bend));
}

void sway_destroy(Gpu& gpu, Sway& sway)
{
    buffer_destroy(gpu, sway.places);
    buffer_destroy(gpu, sway.rest);
    for (VkPipeline pipeline : {sway.lean, sway.bend}) if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    for (VkPipelineLayout layout : {sway.lean_layout, sway.bend_layout}) if (layout) vkDestroyPipelineLayout(gpu.device, layout, nullptr);
    sway = {};
}

// book-begin: sway-record
void sway_record(Sway& sway, const SwayTables& tables, VkCommandBuffer cmd, const SwayTargets& to, const Onlooker* who, const Wind& wind, double clock, bool fresh, uint32_t mistake,
                 bool& changed)
{
    changed = false;
    if (sway.count == 0) return;
    const float now = wind_clock(clock, wind.street > 0), before = fresh || !sway.started ? now : sway.clock;
    // Without wind, or while the clock is held: once more for each frame slot, whose lists differ. Then only what is bent more or less because the camera has moved.
    const bool still = (wind.strength <= 0 || now == before) && wind.strength == sway.strength;
    sway.strength = wind.strength;
    sway.calm = still ? sway.calm + 1 : 0;
    sway.clock = now;
    const bool first = fresh || !sway.started;
    sway_choose(sway, tables, who, wind.strength, now, still, first);
    if (still && sway.started && sway.calm > kFramesInFlight + 1 && sway.turns == 0) return;
    changed = true;
    sway.started = true;

    // Tables and vertices exist once. Whoever read them in the frame before must be done, and what it has written is where things were.
    constexpr VkPipelineStageFlags2 kCompute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, kDrawn = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                                    kBuild = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, kCopy = VK_PIPELINE_STAGE_2_COPY_BIT;
    constexpr VkAccessFlags2 kRead = VK_ACCESS_2_SHADER_STORAGE_READ_BIT, kWrite = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    memory_barrier(cmd, kCompute | kDrawn | kBuild | kCopy, kWrite | VK_ACCESS_2_TRANSFER_WRITE_BIT, kCompute, kRead | kWrite);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, sway.lean);
    const LeanPush lean = {.places = sway.places.address, .instances = to.instances, .movement = to.movement, .list = to.list, .wind = wind, .clock = now, .clock_before = before,
                           .count = sway.count, .first_moving = to.first_moving, .mistake = mistake, .trembles = tables.trembles && wind.street <= 0 ? 1u : 0u};
    vkCmdPushConstants(cmd, sway.lean_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(lean), &lean);
    vkCmdDispatch(cmd, (sway.count + kSwayGroup - 1) / kSwayGroup, 1, 1);
    if (sway.bend) vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, sway.bend);
    for (const BendJob& job : tables.jobs) {
        if ((sway.turns >> job.hand & 1) == 0) continue;
        Wind in_crown = wind;
        in_crown.strength *= sway.hands[job.hand].share;
        BendPush bend = bend_push(job, in_crown, now);
        bend.rest = sway.rest.address, bend.vertices = to.vertices, bend.ways = to.ways;
        bend.fresh = first, bend.mistake = mistake;
        vkCmdPushConstants(cmd, sway.bend_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(bend), &bend);
        vkCmdDispatch(cmd, (job.count + kSwayGroup - 1) / kSwayGroup, 1, 1);
    }
    memory_barrier(cmd, kCompute, kWrite, kCompute | kDrawn | kBuild | kCopy, kRead | VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT);
}
// book-end: sway-record
