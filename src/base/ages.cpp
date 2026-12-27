#include "base/ages.h"

#include "base/log.h"
#include "base/model.h"
#include "base/share_work.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <format>
#include <functional>
#include <numeric>
#include <span>

namespace {

constexpr VkBufferUsageFlags kReadByAddress = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
constexpr float kLeastGround = 0.2f;     // metres: nobody stands on what is narrower
constexpr float kSlim = 0.75f;            // half a width: what is not wider all around does not stand on several steps
constexpr float kStep = 0.2f;             // the highest there is
constexpr float kMarkBeside = 0.08f;      // as far beside and above its edge a mark may be seen

// Whole numbers in, so that every compiler finds the same: a random number from 0 to 1 for a place and a purpose.
float own_number(glm::vec3 at, uint32_t purpose)
{
    uint32_t h = purpose * 0xcb1ab31fu;
    for (int k = 0; k < 3; ++k) {
        h ^= static_cast<uint32_t>(static_cast<int32_t>(std::lround(std::clamp(at[k], -1e6f, 1e6f) * 100.0f))) * (k == 0 ? 0x8da6b343u : k == 1 ? 0xd8163841u : 0x9e3779b1u);
        h = (h ^ (h >> 15)) * 0x2c1b3c6du;
        h = (h ^ (h >> 12)) * 0x297a2d39u;
        h ^= h >> 15;
    }
    return static_cast<float>(h >> 8) * (1.0f / 16777216.0f);
}
uint32_t in_bits(float share) { return static_cast<uint32_t>(std::lround(std::clamp(share, 0.0f, 1.0f) * 255.0f)); }

bool is_old(const MaterialData& m) { return m.age > 0 || m.pale > 0 || m.rust > 0; }
bool still(const NodeData& node) { return node.moving == kNoNode && node.skin == kNoSkin && !(node.sways > 0); }

// ---- The ground along a foot -------------------------------------------------------

// A place beside a thing, from which one looks straight down.
struct Look {
    glm::vec2 at;                   // x and z
    float from, to;                 // heights: the ground must lie between them, and the highest counts
    float found = kNoFoot;
};

// A thing that stands: which of the looks are its own.
struct Stander {
    uint32_t node, first;
    std::array<uint32_t, 4> counts;
    glm::vec2 middle, along, half;
};

// Whether a node stands upright, and the box around it, seen from above.
bool box_of(const ModelData& data, const NodeData& node, Stander& s, float& bottom, float& height)
{
    glm::vec3 lo(1e30f), hi(-1e30f);
    const MeshRange& mesh = data.meshes[node.mesh];
    for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
        lo = glm::min(lo, data.primitives[mesh.first_primitive + i].min);
        hi = glm::max(hi, data.primitives[mesh.first_primitive + i].max);
    }
    const glm::mat3 turn(node.world);
    const glm::vec3 size(glm::length(turn[0]), glm::length(turn[1]), glm::length(turn[2]));
    if (!(lo.x <= hi.x) || !(std::min({size.x, size.y, size.z}) > 1e-6f) || !(turn[1].y / size.y > 0.995f)) return false;
    const glm::vec2 along(turn[0].x / size.x, turn[0].z / size.x);
    if (!(glm::length(along) > 0.99f)) return false;
    const glm::vec3 middle = node.world * glm::vec4((lo + hi) * 0.5f, 1);
    s.middle = {middle.x, middle.z};
    s.along = along / glm::length(along);
    s.half = glm::vec2((hi.x - lo.x) * size.x, (hi.z - lo.z) * size.z) * 0.5f;
    height = (hi.y - lo.y) * size.y;
    bottom = middle.y - height * 0.5f;
    // Shorter than a hand's breadth on both sides, or larger than any house: no foot that anybody sees.
    return std::max(s.half.x, s.half.y) > 0.05f && std::max(s.half.x, s.half.y) < 100.0f && std::isfinite(bottom + s.middle.x + s.middle.y);
}

// book-begin: foot-looks
constexpr float kBeside = 0.06f;    // metres in front of a side

std::vector<Look> looks_of(Stander& s, float bottom, float height)
{
    std::vector<Look> looks;
    const float above = std::clamp(kAboveFootShare * height, kLeastAboveFoot, kAboveFoot);
    const glm::vec2 across(-s.along.y, s.along.x);
    for (int side = 0; side < 4; ++side) {
        const bool along_across = side < 2;                 // the axis that runs along this side
        const float out = side % 2 == 0 ? 1.0f : -1.0f, half = along_across ? s.half.y : s.half.x, away = (along_across ? s.half.x : s.half.y) + kBeside;
        const uint32_t count = std::clamp(static_cast<uint32_t>(std::ceil(2 * half / kFootStep)) + 1, 2u, kMostFoot);
        for (uint32_t i = 0; i < count; ++i) {
            const float t = 2 * static_cast<float>(i) / static_cast<float>(count - 1) - 1;
            const glm::vec2 at = s.middle + (along_across ? s.along * (out * away) + across * (t * half) : across * (out * away) + s.along * (t * half));
            looks.push_back({at, bottom + above, bottom - kBelowFoot});
        }
        s.counts[side] = count;
    }
    return looks;
}
// book-end: foot-looks

// The looks, sorted into squares: which of them a triangle can answer.
class Squares {
public:
    explicit Squares(const std::vector<Look>& looks) : looks_(looks)
    {
        for (const Look& l : looks) lo_ = glm::min(lo_, l.at), hi_ = glm::max(hi_, l.at);
        const glm::vec2 size = hi_ - lo_;
        side_ = std::max(0.5f, std::max(size.x, size.y) / 2000.0f);
        wide_ = static_cast<int>(size.x / side_) + 1;
        high_ = static_cast<int>(size.y / side_) + 1;
        first_.assign(static_cast<size_t>(wide_) * high_ + 1, 0);
        for (const Look& l : looks) ++first_[square(l.at) + 1];
        std::partial_sum(first_.begin(), first_.end(), first_.begin());
        numbers_.resize(looks.size());
        std::vector<uint32_t> next(first_.begin(), first_.end() - 1);
        for (uint32_t i = 0; i < looks.size(); ++i) numbers_[next[square(looks[i].at)]++] = i;
    }
    // Calls each(number) for every look in the squares that this rectangle touches.
    template <typename Each>
    void in(glm::vec2 lo, glm::vec2 hi, const Each& each) const
    {
        if (hi.x < lo_.x || hi.y < lo_.y || lo.x > hi_.x || lo.y > hi_.y) return;
        const int left = column(lo.x, lo_.x, wide_), right = column(hi.x, lo_.x, wide_), top = column(lo.y, lo_.y, high_), bottom = column(hi.y, lo_.y, high_);
        for (int z = top; z <= bottom; ++z) {
            const size_t row = static_cast<size_t>(z) * wide_;
            for (uint32_t i = first_[row + left]; i < first_[row + right + 1]; ++i) each(numbers_[i]);
        }
    }
    bool any_in(glm::vec2 lo, glm::vec2 hi) const
    {
        bool any = false;
        in(lo, hi, [&](uint32_t i) { any = any || (looks_[i].at.x >= lo.x && looks_[i].at.x <= hi.x && looks_[i].at.y >= lo.y && looks_[i].at.y <= hi.y); });
        return any;
    }

private:
    int column(float x, float from, int count) const { return std::clamp(static_cast<int>((x - from) / side_), 0, count - 1); }
    size_t square(glm::vec2 at) const { return static_cast<size_t>(column(at.y, lo_.y, high_)) * wide_ + column(at.x, lo_.x, wide_); }
    const std::vector<Look>& looks_;
    glm::vec2 lo_ = glm::vec2(1e30f), hi_ = glm::vec2(-1e30f);
    float side_ = 1;
    int wide_ = 1, high_ = 1;
    std::vector<uint32_t> first_, numbers_;
};

// Ground is what does not wear itself, stands still, has no holes and is no plant: pavement, kerbs, steps, floors. A crate on
// which another one stands is no ground, and the upper one gets no foot.
bool is_ground(const ModelData& data, const NodeData& node, const Primitive& part)
{
    const MaterialData& m = data.materials[part.material];
    return still(node) && data.meshes[node.mesh].windy == Windy::No && !is_old(m) && !m.alpha_mask && !m.soft && !(m.leaf > 0) && !(m.pane > 0) && !(m.clear > 0);
}

// book-begin: look-down
// Looks down from all places at once. Not each place goes through the triangles, but each triangle that faces up through the places
// above it: that needs no structure for rays, and everything is touched once.
void look_down(const ModelData& data, std::vector<Look>& looks)
{
    if (looks.empty()) return;
    const Squares squares(looks);
    float lowest = 1e30f, highest = -1e30f;
    for (const Look& l : looks) lowest = std::min(lowest, l.to), highest = std::max(highest, l.from);
    share_work(static_cast<uint32_t>(data.nodes.size()), work_threads(), [&](uint32_t number) {
        const NodeData& node = data.nodes[number];
        const MeshRange& mesh = data.meshes[node.mesh];
        for (uint32_t k = 0; k < mesh.primitive_count && !node.reserved; ++k) {
            const Primitive& part = data.primitives[mesh.first_primitive + k];
            if (part.index_count < 3 || !is_ground(data, node, part)) continue;
            glm::vec3 lo, hi;
            world_box(node.world, part.min, part.max, lo, hi);
            // Nothing narrower than a step is stood on, and most things are nowhere near a foot.
            if (hi.x - lo.x < kLeastGround || hi.z - lo.z < kLeastGround || lo.y > highest || hi.y < lowest || !squares.any_in({lo.x, lo.z}, {hi.x, hi.z})) continue;
            const ModelVertex* vertices = &data.vertices[part.first_vertex];
            for (uint32_t i = 0; i + 2 < part.index_count; i += 3) {
                glm::vec3 p[3];
                for (int c = 0; c < 3; ++c) p[c] = node.world * glm::vec4(vertices[data.indices[part.first_index + i + c]].position, 1);
                const glm::vec2 a(p[0].x, p[0].z), b = glm::vec2(p[1].x, p[1].z) - a, c = glm::vec2(p[2].x, p[2].z) - a;
                const float area = b.x * c.y - b.y * c.x;           // twice, seen from above
                const glm::vec3 normal = glm::cross(p[1] - p[0], p[2] - p[0]);
                if (!(std::abs(area) > 1e-8f) || !(std::abs(normal.y) > 0.7f * glm::length(normal))) continue;
                squares.in(glm::min(a, glm::min(a + b, a + c)), glm::max(a, glm::max(a + b, a + c)), [&](uint32_t which) {
                    Look& look = looks[which];
                    const glm::vec2 q = look.at - a;
                    const float u = (q.x * c.y - q.y * c.x) / area, v = (b.x * q.y - b.y * q.x) / area;
                    if (u < 0 || v < 0 || u + v > 1) return;
                    const float height = p[0].y + u * (p[1].y - p[0].y) + v * (p[2].y - p[0].y);
                    if (height > look.from || height < look.to) return;
                    // Several threads may find ground for the same place. The highest stays, whoever comes first.
                    std::atomic_ref<float> found(look.found);
                    float was = found.load(std::memory_order_relaxed);
                    while (height > was && !found.compare_exchange_weak(was, height, std::memory_order_relaxed)) {}
                });
            }
        }
    });
}
// book-end: look-down

// What other things do to it. Something slim stands on one height or on two sides of a kerb: whatever is much higher beside it is a box that somebody
// has put down there.
void take_out_neighbours(std::span<Look> all, glm::vec2 half)
{
    if (std::max(half.x, half.y) > kSlim) return;
    float lowest = 1e30f;
    for (const Look& l : all) if (l.found > kNoFoot) lowest = std::min(lowest, l.found);
    for (Look& l : all) if (l.found > lowest + kStep) l.found = lowest;
}
// Before a wall, too, a box is no step: what is higher than both sides of it, and not wider than half a metre, counts as they do. At the
// end of a side only what is too high for a step does.
void take_out_bumps(std::span<Look> side)
{
    for (size_t wide = 1; wide <= 2 && wide + 1 < side.size(); ++wide) {
        for (const bool at_end : {false, true}) {
            const auto from_edge = [&](size_t i) -> float& { return side[at_end ? side.size() - 1 - i : i].found; };
            const float beside = from_edge(wide);
            bool higher = beside > kNoFoot;
            for (size_t i = 0; i < wide; ++i) higher = higher && from_edge(i) > beside + kStep;
            for (size_t i = 0; i < wide && higher; ++i) from_edge(i) = beside;
        }
    }
    for (size_t wide = 1; wide <= 3; ++wide) {
        for (size_t i = 1; i + wide < side.size(); ++i) {
            const float beside = std::max(side[i - 1].found, side[i + wide].found);
            const std::span<Look> between = side.subspan(i, wide);
            if (beside == kNoFoot || !std::ranges::all_of(between, [&](const Look& l) { return l.found > beside + 0.02f; })) continue;
            for (Look& l : between) l.found = beside;
        }
    }
}

// ---- Marks -------------------------------------------------------------------------

// book-begin: marks
// Every sill of a street has the same mesh, but no two leave the same streaks: some hardly any, some long ones.
std::vector<AgeMark> marks_of(const ModelData& data, uint32_t mistake)
{
    std::vector<AgeMark> marks;
    for (const NodeData& node : data.nodes) {
        const MeshRange& mesh = data.meshes[node.mesh];
        if (mesh.mark_count == 0 || !still(node)) continue;
        const glm::mat3 turn(node.world);
        const glm::vec3 outwards = turn[2] / std::max(glm::length(turn[2]), 1e-9f);
        const glm::vec2 way(outwards.x, outwards.z);
        if (!(glm::length(way) > 0.99f)) continue;          // it lies on its back: nothing runs down there
        for (uint32_t i = 0; i < mesh.mark_count; ++i) {
            const MeshMark& m = data.marks[mesh.first_mark + i];
            const glm::vec3 at = node.world * glm::vec4(m.at, 1);
            const float luck = own_number(at, 1), long_ones = own_number(at, 2);
            const float strength = mistake == kBreakAllSameAge ? 0.75f : luck < 0.25f ? 0.15f : 0.40f + 0.75f * (luck - 0.25f);
            AgeMark mark = {.at = at, .half_wide = m.half_wide * glm::length(turn[0]), .way = way / glm::length(way), .length = m.length * glm::length(turn[1]) * (mistake == kBreakAllSameAge ? 0.75f : 0.45f + 0.55f * long_ones)};
            mark.more = in_bits(strength) | in_bits(m.rust) << 8 | static_cast<uint32_t>(own_number(at, 3) * 65535.0f) << 16;
            const float all = mark.at.x + mark.at.y + mark.at.z + mark.half_wide + mark.length;
            if (std::isfinite(all) && mark.half_wide > 0 && mark.length > 0 && glm::length(mark.at) < 1e5f) marks.push_back(mark);
        }
    }
    return marks;
}
// book-end: marks

// The box around a mark, with a little to spare at its sides for what rust does around a bolt.
void box_of(const AgeMark& m, glm::vec3& lo, glm::vec3& hi)
{
    const glm::vec2 across = glm::abs(glm::vec2(m.way.y, m.way.x)) * (m.half_wide + kMarkBeside) + glm::abs(m.way) * kMarkReach;
    lo = m.at - glm::vec3(across.x, m.length, across.y);
    hi = m.at + glm::vec3(across.x, kMarkBeside, across.y);
}

// book-begin: grid
// A pixel must not search through thousands of marks. The space around them is a grid of cells, about a metre wide, and each cell has a
// list of the marks that reach into it: at most kMostInCell, the largest ones.
void sort_into_cells(AgesFound& out, uint32_t mistake)
{
    if (out.marks.empty()) return;
    glm::vec3 lo(1e30f), hi(-1e30f);
    for (const AgeMark& m : out.marks) {
        glm::vec3 low, high;
        box_of(m, low, high);
        lo = glm::min(lo, low), hi = glm::max(hi, high);
    }
    const auto cells_for = [&](float side) { return glm::uvec3((hi - lo) / side) + 1u; };
    float side = kLeastCell;
    const auto too_many = [](glm::uvec3 n) { return static_cast<double>(n.x) * n.y * n.z > kMostAgeCells; };
    while (too_many(cells_for(side))) side *= 1.1f;
    out.corner = lo;
    out.per_metre = 1 / side;
    out.size = cells_for(side);
    std::vector<std::vector<uint32_t>> lists(size_t{out.size.x} * out.size.y * out.size.z);
    for (uint32_t number = 0; number < out.marks.size(); ++number) {
        glm::vec3 low, high;
        box_of(out.marks[number], low, high);
        const auto cell = [&](glm::vec3 at) { return glm::min(glm::uvec3(glm::max((at - lo) * out.per_metre, glm::vec3(0))), out.size - 1u); };
        const glm::uvec3 begin = cell(low), end = mistake == kBreakMarkInOneCell ? begin : cell(high);
        for (uint32_t y = begin.y; y <= end.y; ++y) for (uint32_t z = begin.z; z <= end.z; ++z) for (uint32_t x = begin.x; x <= end.x; ++x) lists[(size_t{y} * out.size.z + z) * out.size.x + x].push_back(number);
    }
    out.cells.reserve(lists.size());
    for (std::vector<uint32_t>& list : lists) {
        if (list.size() > kMostInCell) {
            const auto area = [&](uint32_t number) { return out.marks[number].half_wide * out.marks[number].length * static_cast<float>(out.marks[number].more & 0xff); };
            std::ranges::stable_sort(list, std::greater<>(), area);
            out.dropped += static_cast<uint32_t>(list.size()) - kMostInCell;
            list.resize(kMostInCell);
            std::ranges::sort(list);
        }
        out.cells.push_back(static_cast<uint32_t>(out.members.size()) | static_cast<uint32_t>(list.size()) << 24);
        out.members.insert(out.members.end(), list.begin(), list.end());
    }
}
// book-end: grid

}   // namespace

bool ages_wanted(const ModelData& data)
{
    return std::ranges::any_of(data.instances, [&](const Instance& i) { return is_old(data.materials[data.primitives[i.primitive].material]); });
}

// book-begin: ages
AgesFound ages_find(const ModelData& data, uint32_t mistake)
{
    AgesFound out;
    if (!ages_wanted(data)) return out;
    out.things.resize(data.instances.size());
    std::vector<Stander> standers;
    std::vector<Look> looks;
    std::vector<uint32_t> stander_of(data.nodes.size(), UINT32_MAX);
    for (uint32_t number = 0; number < data.nodes.size(); ++number) {
        const NodeData& node = data.nodes[number];
        const MeshRange& mesh = data.meshes[node.mesh];
        // Neighbours are of different years, and all parts of a thing of the same.
        const glm::vec3 place(node.world[3]);
        const bool same = mistake == kBreakAllSameAge;
        const float older = same ? 1.0f : 0.70f + 0.50f * own_number(place, 11), paler = same ? 1.0f : 0.55f + 0.90f * own_number(place, 12);
        bool old = false;
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            const Primitive& part = data.primitives[mesh.first_primitive + i];
            const MaterialData& m = data.materials[part.material];
            if (!is_old(m)) continue;
            old = true;
            glm::vec3 lo, hi;
            world_box(node.world, part.min, part.max, lo, hi);
            out.things[node.first_instance + i] = {.look = in_bits(m.age * older) | in_bits(m.pale * paler) << 8 | in_bits(m.rust) << 16 | (still(node) ? kStandsStill : 0u), .low = std::isfinite(lo.y) ? lo.y : 0.0f};
        }
        Stander s = {.node = number};
        float bottom = 0, height = 0;
        if (!old || node.reserved || (!still(node) && mistake != kBreakFootMoves) || !box_of(data, node, s, bottom, height)) continue;
        s.first = static_cast<uint32_t>(looks.size());
        const std::vector<Look> own = looks_of(s, bottom, height);
        looks.insert(looks.end(), own.begin(), own.end());
        if (mistake == kBreakFootOfBox) for (size_t i = s.first; i < looks.size(); ++i) looks[i].found = bottom;
        standers.push_back(s);
    }
    if (mistake != kBreakFootOfBox) look_down(data, looks);
    for (Stander& s : standers) {
        const auto first_look = looks.begin() + s.first;
        take_out_neighbours({first_look, size_t{s.counts[0]} + s.counts[1] + s.counts[2] + s.counts[3]}, s.half);
        uint32_t from = 0, counts = 0;
        const auto begin = static_cast<uint32_t>(out.ground.size());
        for (int side = 0; side < 4; ++side) {
            const std::span<Look> own(first_look + from, s.counts[side]);
            from += s.counts[side];
            take_out_bumps(own);
            // It hangs, with a ledge beside it at the most, or leans on another house.
            if (2 * std::ranges::count(own, kNoFoot, &Look::found) > std::ssize(own)) continue;
            counts |= s.counts[side] << (8 * side);
            for (const Look& l : own) out.ground.push_back(l.found);
        }
        if (counts == 0) continue;
        ++out.standing;
        const NodeData& node = data.nodes[s.node];
        for (uint32_t i = 0; i < data.meshes[node.mesh].primitive_count; ++i) {
            AgedThing& thing = out.things[node.first_instance + i];
            if (thing.look == 0) continue;
            thing.first = begin, thing.counts = counts, thing.middle = s.middle, thing.along = s.along, thing.half = s.half;
        }
    }
    out.marks = marks_of(data, mistake);
    sort_into_cells(out, mistake);
    return out;
}
// book-end: ages

std::string ages_problem(const AgesFound& a, size_t instances)
{
    if (a.things.empty()) return a.marks.empty() ? "" : "marks without things";
    if (a.things.size() != instances) return std::format("{} things for {} objects", a.things.size(), instances);
    for (const AgedThing& t : a.things) {
        const uint64_t end = uint64_t{t.first} + (t.counts & 0xff) + (t.counts >> 8 & 0xff) + (t.counts >> 16 & 0xff) + (t.counts >> 24);
        if (t.counts != 0 && end > a.ground.size()) return "a foot beyond the end of the heights";
        for (int side = 0; side < 4; ++side) if ((t.counts >> (8 * side) & 0xff) == 1) return "a side with a single height";
        if (!(std::min(t.half.x, t.half.y) >= 0) || !(glm::length(t.along) > 0.9f)) return "a box that is none";
    }
    if (size_t{a.size.x} * a.size.y * a.size.z != a.cells.size()) return "a grid of another size";
    for (const uint32_t cell : a.cells) {
        if ((cell >> 24) > kMostInCell || size_t{cell & 0xffffff} + (cell >> 24) > a.members.size()) return "a cell beyond the end of the lists";
    }
    if (std::ranges::any_of(a.members, [&](uint32_t mark) { return mark >= a.marks.size(); })) return "a mark that is not there";
    return "";
}

AgeData ages_on_cpu(const AgesFound& a, float much, uint32_t mistake)
{
    const auto address = [](const auto& list) { return reinterpret_cast<uint64_t>(list.data()); };
    if (a.things.empty()) return {};
    return {.things = address(a.things), .ground = address(a.ground), .marks = address(a.marks), .cells = address(a.cells), .members = address(a.members), .much = much, .mistake = mistake,
            .grid = glm::vec4(a.corner, a.per_metre), .size = glm::uvec4(a.size, 0)};
}

bool ages_upload(Gpu& gpu, const AgesFound& found, Ages& out)
{
    if (found.things.empty()) return true;
    const auto up = [&](const auto& list, GpuBuffer& buffer) {
        return list.empty() || buffer_create_with_data(gpu, kReadByAddress, list.data(), list.size() * sizeof(list[0]), buffer);
    };
    if (!up(found.things, out.things) || !up(found.ground, out.ground) || !up(found.marks, out.marks) || !up(found.cells, out.cells) || !up(found.members, out.members)) {
        log_warn("no memory for the marks of the years, everything looks new");
        ages_destroy(gpu, out);
        return false;
    }
    out.data = {.things = out.things.address, .ground = out.ground.address, .marks = out.marks.address, .cells = out.cells.address, .members = out.members.address,
                .grid = glm::vec4(found.corner, found.per_metre), .size = glm::uvec4(found.size, 0)};
    log_info("used things: {} stand on the ground, {} marks in {} x {} x {} cells of {:.2f} m, {} left out where more than {} meet", found.standing, found.marks.size(), found.size.x, found.size.y, found.size.z,
             found.per_metre > 0 ? 1 / found.per_metre : 0.0f, found.dropped, kMostInCell);
    return true;
}

void ages_destroy(Gpu& gpu, Ages& ages)
{
    for (GpuBuffer* buffer : {&ages.things, &ages.ground, &ages.marks, &ages.cells, &ages.members}) buffer_destroy(gpu, *buffer);
    ages.data = {};
}
