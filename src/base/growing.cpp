#include "base/growing.h"

#include "base/frame_stamps.h"
#include "base/log.h"
#include "base/platform.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>
#include <utility>

namespace {

constexpr uint32_t kMostResting = 4096, kMostOthers = 1024;     // stones, clods, straw; and things of two materials
constexpr float kLeast = 1e-3f;
constexpr float kThinks = 0.04f;              // seconds; on this processor it takes 5 to 7 ms with one core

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

// A run holds things of one kind whose meshes have as many parts. What sways in one part comes first: that is nearly everything.
std::vector<ComingWish> growth_wishes(const ModelData& data)
{
    if (!data.growth) return {};
    const GrowthMap& map = *data.growth;
    std::vector<ComingWish> wishes = {{Kind::Sways, kMostGrown, {}}};
    std::vector<uint8_t> known(data.meshes.size(), 0);
    const auto put = [&](uint32_t mesh, bool sways) {
        if (std::exchange(known[mesh], uint8_t{1})) return;
        const Kind kind = sways ? Kind::Sways : Kind::Rests;
        const uint32_t parts = data.meshes[mesh].primitive_count;
        auto to = std::ranges::find_if(wishes, [&](const ComingWish& w) { return w.kind == kind && (w.meshes.empty() ? parts == 1 : data.meshes[w.meshes[0]].primitive_count == parts); });
        if (to == wishes.end()) to = wishes.insert(to, {kind, parts > 1 ? kMostOthers : kMostResting, {}});
        to->meshes.push_back(mesh);
    };
    for (const GrowthKind& k : map.kinds) {
        for (const GrowthKind::Size& s : k.sizes) for (uint32_t i = 0; i < s.count; ++i) put(map.meshes[s.first + i], true);
        if (k.lanes > 0) put(map.meshes[k.first_lane], true), put(map.meshes[k.first_lane + 1], true);
    }
    // A mesh that sways in one place and rests in another counts as one that sways.
    for (const bool sways : {true, false}) for (const GrowthThing& t : map.things) if ((t.sways > 0) == sways) put(map.meshes[t.mesh], sways);
    return wishes;
}

void Growing::start(const ModelData& data, const Comings& comings, bool somebody_waits)
{
    map_ = data.growth;
    in_a_hurry_ = somebody_waits;
    if (!map_) return;
    grids_ = growth_grids(*map_);
    glm::mat4 place(1);
    for (const NodeData& n : data.nodes) if (n.mesh == map_->ground && !n.reserved) place = n.world;
    ground_ = growth_ground(*map_, data, map_->ground, place);
    // The runs stand in the order of the model's objects, what rests before what sways, and not in that of the wishes.
    runs_.assign(data.meshes.size(), UINT32_MAX);
    for (const ComingWish& wish : growth_wishes(data)) {
        const auto run = std::ranges::find_if(comings.runs(), [&](const ComingRun& r) { return r.kind == wish.kind && r.count == wish.count && r.meshes == wish.meshes; });
        for (const uint32_t mesh : wish.meshes) if (run != comings.runs().end()) runs_[mesh] = static_cast<uint32_t>(run - comings.runs().begin());
    }
}

// book-begin: growing-step
Growing::Chosen Growing::choose(glm::vec2 at, int mistake) const
{
    const auto began = std::chrono::steady_clock::now();
    Chosen chosen;
    if ((mistake == kBreakChoosesSlowly || mistake == kBreakWindowWaits) && facts_.steps > 0) {
        const uint32_t until = asked_before_ + (mistake == kBreakChoosesSlowly ? 5 : 1);         // twenty seconds at most
        for (int i = 0; i < 2000 && asked_ < until; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        if (mistake == kBreakWindowWaits) std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    chosen.around = at;
    growth_squares(*map_, grids_, at, reach_, chosen.squares, mistake);
    chosen.change = growth_change(now_, chosen.squares);
    chosen.places.reserve(chosen.change.comes.size());
    for (const uint32_t i : chosen.change.comes) chosen.places.push_back(growth_stands(*map_, chosen.squares[i], ground_, mistake));
    chosen.took = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count();
    return chosen;
}

void Growing::hand_in(Comings& comings, Chosen chosen, bool at_once, int mistake)
{
    const auto began = std::chrono::steady_clock::now();
    for (const uint32_t i : chosen.change.goes) if (handles_[i] && mistake != kBreakGrowsOn) comings.remove(runs_[now_[i].mesh], handles_[i], at_once);
    // Those that stay keep their places; both lists are in the same order.
    std::vector<Handle> kept(chosen.squares.size());
    size_t old = 0;
    for (size_t i = 0; i < kept.size(); ++i) {
        while (old < now_.size() && now_[old].place < chosen.squares[i].place) ++old;
        if (old < now_.size() && now_[old].place == chosen.squares[i].place) kept[i] = handles_[mistake == kBreakGrowsMixed ? now_.size() - 1 - old : old];
    }
    for (size_t i = 0; i < chosen.change.comes.size(); ++i) {
        const uint32_t which = chosen.change.comes[i];
        const GrownSquare& s = chosen.squares[which];
        kept[which] = comings.spawn(runs_[s.mesh], s.mesh, chosen.places[i], std::max(growth_sways(*map_, s), kLeast), at_once);
    }
    now_ = std::move(chosen.squares), handles_ = std::move(kept);
    facts_.around = chosen.around, facts_.sum = 14695981039346656037u;
    for (const GrownSquare& s : now_) for (const uint64_t n : {s.place, uint64_t{s.mesh}}) facts_.sum = (facts_.sum ^ n) * 1099511628211u;
    facts_.there = static_cast<uint32_t>(now_.size()), facts_.most = std::max(facts_.most, facts_.there);
    if (facts_.steps++ == 0) return;
    facts_.chosen_in = std::max(facts_.chosen_in, chosen.took);
    facts_.handed_in = std::max(facts_.handed_in, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count());
}

void Growing::step(Comings& comings, glm::vec3 eye, float seconds, bool cut, const GrowthReach& wanted, int mistake)
{
    if (!map_) return;
    const glm::vec2 at(eye.x, eye.z);
    const GrowthReach reach = growth_from_above(wanted, eye.y - ground_(at));
    const bool jumped = facts_.steps == 0 || cut || glm::distance(at, before_) > 20;
    const float speed = glm::distance(at, before_) / std::max(seconds, 1e-3f);
    before_ = at;
    // To go through three square kilometres of map takes longer than a frame may: another thread does it. What it has found always comes in as many seconds later, whether it was ready
    // before or not, so the same way gives the same film. Only in a window no frame waits for it.
    if (chosen_.valid()) {
        waited_ += seconds;
        if (jumped) chosen_.get();                          // for a place where nobody is any more
        else if (waited_ < kThinks) return;
        else if (in_a_hurry_ && mistake != kBreakWindowWaits && chosen_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            ++facts_.late, ++asked_;
            return;
        } else {
            const auto began = std::chrono::steady_clock::now();
            frame_stamp("before what grows");
            ++asked_;
            chosen_.wait();
            frame_stamp("waiting for whoever chooses what grows");
            facts_.waited = std::max(facts_.waited, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count());
            hand_in(comings, chosen_.get(), false, mistake);
        }
    }
    const glm::vec2 to = jumped ? glm::round(at * 2.0f) / 2.0f : growth_step(stands_, at, speed);
    if (!jumped && to == stands_ && reach == reach_) return;
    stands_ = to, reach_ = reach, waited_ = 0, asked_before_ = asked_;
    if (jumped) hand_in(comings, choose(to, mistake), true, mistake);
    else chosen_ = std::async(std::launch::async, &Growing::choose, this, to, mistake);
}
// book-end: growing-step
