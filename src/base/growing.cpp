#include "base/growing.h"

#include "base/log.h"
#include "base/platform.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace {

constexpr uint32_t kMostResting = 4096;         // stones, clods, straw
constexpr float kLeast = 1e-3f;

// The meshes of a map, those that sway first: each once, as they are named in it.
void sorted_meshes(const GrowthMap& map, std::vector<uint32_t>& sways, std::vector<uint32_t>& rests)
{
    const auto put = [](std::vector<uint32_t>& to, uint32_t mesh) { if (std::ranges::find(to, mesh) == to.end()) to.push_back(mesh); };
    for (const GrowthKind& k : map.kinds) {
        for (const GrowthKind::Size& s : k.sizes) for (uint32_t i = 0; i < s.count; ++i) put(sways, map.meshes[s.first + i]);
        if (k.lanes > 0) put(sways, map.meshes[k.first_lane]), put(sways, map.meshes[k.first_lane + 1]);
    }
    for (const GrowthThing& t : map.things) if (t.sways > 0) put(sways, map.meshes[t.mesh]);
    for (const GrowthThing& t : map.things) if (t.sways <= 0 && std::ranges::find(sways, map.meshes[t.mesh]) == sways.end()) put(rests, map.meshes[t.mesh]);
}

}   // namespace

void growth_read(const std::filesystem::path& model, ModelData& data)
{
    std::filesystem::path file = model;
    file.replace_extension(".growth");
    std::error_code none;
    if (!std::filesystem::exists(file, none)) return;
    std::vector<uint8_t> bytes;
    GrowthMap map;
    std::string problem = read_file(file, bytes) ? growth_parse(bytes, map) : "it cannot be read";
    if (problem.empty()) problem = growth_problem(map, data.meshes.size());
    if (!problem.empty()) {
        log_warn("'{}': {}; nothing grows", path_text(file), problem);
        return;
    }
    data.growth = std::make_shared<const GrowthMap>(std::move(map));
}

std::string growth_move(GrowthMap& map, const glm::mat4& place, std::span<const uint32_t> mesh_now)
{
    const glm::vec3 by(place[3]);
    if (glm::mat3(place) != glm::mat3(1) || by.x != std::round(by.x) || by.z != std::round(by.z)) return "what grows can only be moved by whole metres, and not be turned";
    map.corner += glm::ivec2(by.x, by.z);
    for (GrowthThing& t : map.things) for (int k = 0; k < 3; ++k) t.rows[k].w += by[k];
    for (uint32_t& mesh : map.meshes) mesh = mesh_now[mesh];
    map.ground = mesh_now[map.ground];
    return {};
}

std::vector<ComingWish> growth_wishes(const ModelData& data)
{
    if (!data.growth) return {};
    std::vector<uint32_t> sways, rests;
    sorted_meshes(*data.growth, sways, rests);
    std::vector<ComingWish> wishes = {{Kind::Sways, kMostGrown, std::move(sways)}};
    if (!rests.empty()) wishes.push_back({Kind::Rests, kMostResting, std::move(rests)});
    return wishes;
}

void Growing::start(const ModelData& data, uint32_t first_run)
{
    map_ = data.growth;
    if (!map_) return;
    run_ = first_run;
    grids_ = growth_grids(*map_);
    glm::mat4 place(1);
    for (const NodeData& n : data.nodes) if (n.mesh == map_->ground && !n.reserved) place = n.world;
    ground_ = growth_ground(*map_, data, map_->ground, place);
    std::vector<uint32_t> sways, rests;
    sorted_meshes(*map_, sways, rests);
    rests_.assign(data.meshes.size(), 0);
    for (const uint32_t mesh : rests) rests_[mesh] = 1;
}

// book-begin: growing-step
void Growing::step(Comings& comings, glm::vec3 eye, float seconds, bool cut, const GrowthReach& reach, int mistake)
{
    if (!map_) return;
    const glm::vec2 at(eye.x, eye.z);
    const bool first = !started_, jumped = first || cut || glm::distance(at, before_) > 20;
    const glm::vec2 to = jumped ? glm::round(at * 2.0f) / 2.0f : growth_step(stands_, at, glm::distance(at, before_) / std::max(seconds, 1e-3f));
    before_ = at;
    const bool others = reach.fine != reach_.fine || reach.middle != reach_.middle || reach.far != reach_.far;
    if (started_ && to == stands_ && !others) return;
    const auto began = std::chrono::steady_clock::now();
    started_ = true, stands_ = to, reach_ = reach;
    growth_squares(*map_, grids_, stands_, reach, next_, mistake);
    const GrowthChange change = growth_change(now_, next_);
    for (const uint32_t i : change.goes) if (handles_[i]) comings.remove(run_ + rests_[now_[i].mesh], handles_[i], jumped);
    // Those that stay keep their places; both lists are in the same order.
    kept_.assign(next_.size(), Handle{});
    size_t old = 0;
    for (size_t i = 0; i < next_.size(); ++i) {
        while (old < now_.size() && now_[old].place < next_[i].place) ++old;
        if (old < now_.size() && now_[old].place == next_[i].place) kept_[i] = handles_[old];
    }
    for (const uint32_t i : change.comes) {
        const GrownSquare& s = next_[i];
        kept_[i] = comings.spawn(run_ + rests_[s.mesh], s.mesh, growth_stands(*map_, s, ground_, mistake), std::max(growth_sways(*map_, s), kLeast), jumped);
    }
    std::swap(now_, next_), std::swap(handles_, kept_);
    facts_.there = static_cast<uint32_t>(now_.size()), facts_.most = std::max(facts_.most, facts_.there), ++facts_.steps;
    if (!first) facts_.slowest = std::max(facts_.slowest, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count());
}
// book-end: growing-step
