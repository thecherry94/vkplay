#include "scenes/space/ship_outline.h"

#include <algorithm>

// book-begin: outline
bool stands_upright(const ShipParts& parts)
{
    float above = 1e9f, beside = 1e9f;          // how close two of them come to each other, from above and from the side
    for (size_t i = 0; i < parts.size(); ++i)
        for (size_t k = 0; k < i; ++k) {
            const glm::vec3 d = parts[i].place - parts[k].place;
            above = std::min(above, glm::length(glm::vec2(d.x, d.z))), beside = std::min(beside, glm::length(glm::vec2(d.y, d.z)));
        }
    return beside > 1.5f * above && above < 0.6f;
}

ShipOutline outline_of(const HullShape& s, bool upright)
{
    // Of each column of cells the one that lies deepest: where that is inside of the hull, one sees hull from above. From the side the same with rows; crown to the left.
    const auto across = static_cast<size_t>(s.cells.x), up = static_cast<size_t>(s.cells.y), deep = static_cast<size_t>(s.cells.z), wide = upright ? up : across, high = upright ? across : up;
    std::vector<float> least(wide * deep, 1e9f);
    for (size_t z = 0; z < deep; ++z)
        for (size_t y = 0; y < high; ++y)
            for (size_t x = 0; x < wide; ++x) least[z * wide + x] = std::min(least[z * wide + x], static_cast<float>(s.far[(z * up + (upright ? up - 1 - x : y)) * across + (upright ? y : x)]) * s.step - 0.5f * s.cell);       // half a cell farther out, or thin wings would be missing: nothing lies inside of them
    ShipOutline out{.low = glm::vec2(1e9f), .high = glm::vec2(-1e9f), .upright = upright};
    const glm::vec2 begins = {upright ? -(s.low.y + s.cell * static_cast<float>(up - 1)) : s.low.x, s.low.z};
    // Between four neighbours a line runs wherever the distance passes zero.
    for (size_t z = 0; z + 1 < deep; ++z)
        for (size_t x = 0; x + 1 < wide; ++x) {
            const float v[4] = {least[z * wide + x], least[z * wide + x + 1], least[(z + 1) * wide + x + 1], least[(z + 1) * wide + x]};
            constexpr glm::vec2 kCorner[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
            glm::vec2 cuts[4];
            int many = 0;
            for (int k = 0; k < 4; ++k)
                if (const float a = v[k], b = v[(k + 1) % 4]; (a < 0) != (b < 0)) cuts[many++] = begins + s.cell * (glm::vec2(x, z) + glm::mix(kCorner[k], kCorner[(k + 1) % 4], a / (a - b)));
            for (int k = 0; k + 1 < many; k += 2) {
                out.lines.push_back({cuts[k], cuts[k + 1]});
                for (const glm::vec2& c : {cuts[k], cuts[k + 1]}) out.low = glm::min(out.low, c), out.high = glm::max(out.high, c);
            }
        }
    return out;
}
// book-end: outline

std::string part_name(const ShipParts& parts, size_t which)
{
    const PartNumbers& p = parts[which];
    const std::string name = kPartNames[static_cast<size_t>(p.kind)];
    const auto same = std::ranges::count(parts, p.kind, &PartNumbers::kind);
    if (same < 2) return name;
    const auto of_it = [&](const PartNumbers& o) { return o.kind == p.kind && std::abs(o.place.x) < 0.3f; };
    if (same < 4 && std::ranges::count_if(parts, of_it) == same) {       // above each other
        const auto higher = std::ranges::count_if(parts, [&](const PartNumbers& o) { return o.kind == p.kind && o.place.y > p.place.y; });
        return (higher == 0 ? "upper " : higher == same - 1 ? "lower " : "middle ") + name;
    }
    if (same < 4) return (p.place.x < -0.3f ? "left " : p.place.x > 0.3f ? "right " : "middle ") + name;
    return name + " " + std::to_string(1 + std::count_if(parts.begin(), parts.begin() + static_cast<ptrdiff_t>(which), [&](const PartNumbers& o) { return o.kind == p.kind; }));
}
