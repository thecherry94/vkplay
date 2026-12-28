#include "base/comings_plan.h"

#include <algorithm>
#include <functional>
#include <utility>

ComingPlaces::ComingPlaces(uint32_t count) : turns_(count, 0)
{
    for (uint32_t i = 0; i < count; ++i) free_.push_back(i);        // sorted, so it is a heap already
}

Handle ComingPlaces::take(uint64_t frame)
{
    for (; !resting_.empty() && frame >= resting_.front().frame + kPlaceRests; resting_.pop_front()) {
        free_.push_back(resting_.front().number);
        std::ranges::push_heap(free_, std::greater{});
    }
    if (free_.empty()) return {};
    std::ranges::pop_heap(free_, std::greater{});
    const uint32_t number = free_.back();
    free_.pop_back();
    ++taken_;
    return {number, ++turns_[number]};
}

bool ComingPlaces::has(Handle handle) const { return handle && handle.number < turns_.size() && turns_[handle.number] == handle.turn; }

bool ComingPlaces::leave(Handle handle)
{
    if (!has(handle)) return false;
    ++turns_[handle.number];
    if (turns_[handle.number] == UINT32_MAX - 1) turns_[handle.number] = 0;     // after two thousand million visitors
    --taken_;
    return true;
}

void ComingPlaces::emptied(uint32_t number, uint64_t frame) { resting_.push_back({number, frame}); }

bool comes_as_stranger(const glm::mat4& was, const glm::mat4& is) { return !(glm::distance(glm::vec3(was[3]), glm::vec3(is[3])) <= kStrangersComeFrom); }

void ComingChanges::want(uint32_t place, const ComingChange& change, bool now)
{
    waiting_.insert_or_assign(place, change);
    now_ = now_ || now;
}

void ComingChanges::shift(glm::vec3 by)
{
    for (auto& [place, change] : waiting_) if (change.there) change.world[3] += glm::vec4(by, 0);
}

std::map<uint32_t, ComingChange> ComingChanges::take(double seconds)
{
    if (waiting_.empty() || !(now_ || seconds - last_ >= kBetweenChanges)) {
        in_a_row_ = 0;
        return {};
    }
    last_ = seconds;
    now_ = false;
    ++in_a_row_;
    return std::exchange(waiting_, {});
}
