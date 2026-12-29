#include "base/room.h"

#include "base/comings_plan.h"      // kPlaceRests

#include <algorithm>
#include <iterator>

Room::Room(uint32_t first, uint32_t count)
{
    if (count > 0) free_[first] = count;
}

void Room::set_free(uint32_t first, uint32_t count)
{
    const auto after = free_.lower_bound(first);
    if (after != free_.end() && after->first == first + count) count += after->second, free_.erase(after);
    const auto here = free_.lower_bound(first);
    if (here != free_.begin()) {
        if (const auto before = std::prev(here); before->first + before->second == first) {
            before->second += count;
            return;
        }
    }
    free_[first] = count;
}

std::optional<uint32_t> Room::take(uint32_t count, uint64_t frame)
{
    for (; !resting_.empty() && frame >= resting_.front().frame + kPlaceRests; resting_.pop_front()) set_free(resting_.front().first, resting_.front().count);
    if (count == 0) return std::nullopt;
    const auto gap = std::ranges::find_if(free_, [&](const auto& g) { return g.second >= count; });
    if (gap == free_.end()) return std::nullopt;
    const auto [first, all] = *gap;
    free_.erase(gap);
    if (all > count) free_[first + count] = all - count;
    taken_[first] = count;
    return first;
}

bool Room::give_back(uint32_t first, uint64_t frame)
{
    const auto own = taken_.find(first);
    if (own == taken_.end()) return false;
    resting_.push_back({first, own->second, frame});
    taken_.erase(own);
    return true;
}

bool Room::put_back(uint32_t first)
{
    const auto own = taken_.find(first);
    if (own == taken_.end()) return false;
    const uint32_t count = own->second;
    taken_.erase(own);
    set_free(first, count);
    return true;
}

uint32_t Room::left() const
{
    uint32_t all = 0;
    for (const auto& [first, count] : free_) all += count;
    return all;
}

uint32_t Room::largest() const
{
    uint32_t most = 0;
    for (const auto& [first, count] : free_) most = std::max(most, count);
    return most;
}
