#include "base/panes.h"

#include <algorithm>
#include <cmath>

namespace {

struct Area {
    int x0, y0, x1, y1;                    // the last two are outside
    bool meets(const Area& o) const { return x0 < o.x1 && o.x0 < x1 && y0 < o.y1 && o.y0 < y1; }
    Area with(const Area& o) const { return {std::min(x0, o.x0), std::min(y0, o.y0), std::max(x1, o.x1), std::max(y1, o.y1)}; }
    int64_t size() const { return int64_t{x1 - x0} * (y1 - y0); }
};

// book-begin: box-on-screen
// The rectangle around a box, seen through view_proj. A corner behind the
// camera has no place on the screen, so the box's edges are cut where they
// come too close; what is left of them spans the rectangle. Empty: nothing is.
bool box_on_screen(glm::vec3 min, glm::vec3 max, const glm::mat4& view_proj, VkExtent2D picture, Area& out)
{
    constexpr float kClosest = 1e-3f;       // clip-space w: metres in front of the camera
    glm::vec4 corners[8];
    for (int i = 0; i < 8; ++i) corners[i] = view_proj * glm::vec4(i & 1 ? max.x : min.x, i & 2 ? max.y : min.y, i & 4 ? max.z : min.z, 1.0f);
    glm::vec2 lo(1e30f), hi(-1e30f);
    const auto take = [&](const glm::vec4& p) {
        const glm::vec2 at = glm::clamp(glm::vec2(p) / p.w, glm::vec2(-4.0f), glm::vec2(4.0f));     // far outside is outside
        lo = glm::min(lo, at);
        hi = glm::max(hi, at);
    };
    for (int i = 0; i < 8; ++i) {
        if (corners[i].w >= kClosest) take(corners[i]);
        for (int axis = 1; axis < 8; axis *= 2) {
            if (i & axis) continue;
            const glm::vec4 a = corners[i], b = corners[i | axis];
            if ((a.w >= kClosest) != (b.w >= kClosest)) {
                glm::vec4 p = glm::mix(a, b, (kClosest - a.w) / (b.w - a.w));
                p.w = kClosest;
                take(p);
            }
        }
    }
    if (!(lo.x <= hi.x)) return false;
    // A pixel more on all sides: the picture is shifted by part of one in each frame.
    const glm::vec2 size(static_cast<float>(picture.width), static_cast<float>(picture.height));
    const glm::vec2 from = (lo * 0.5f + 0.5f) * size - 1.0f, to = (hi * 0.5f + 0.5f) * size + 1.0f;
    const int width = static_cast<int>(picture.width), height = static_cast<int>(picture.height);
    out = {std::max(static_cast<int>(std::floor(from.x)), 0) / 8 * 8, std::max(static_cast<int>(std::floor(from.y)), 0) / 8 * 8,
           std::min((static_cast<int>(std::ceil(to.x)) + 7) / 8 * 8, width), std::min((static_cast<int>(std::ceil(to.y)) + 7) / 8 * 8, height)};
    return out.x0 < out.x1 && out.y0 < out.y1;
}
// book-end: box-on-screen

}   // namespace

std::vector<VkRect2D> pane_areas(std::span<const ModelDraw> draws, const glm::mat4& view_proj, VkExtent2D picture)
{
    std::vector<Area> areas;
    const auto add = [&](Area area) {
        // What it meets becomes one with it, and that may meet others.
        for (size_t i = 0; i < areas.size();) {
            if (!areas[i].meets(area)) {
                ++i;
                continue;
            }
            area = area.with(areas[i]);
            areas.erase(areas.begin() + static_cast<ptrdiff_t>(i));
            i = 0;
        }
        areas.push_back(area);
    };
    for (const ModelDraw& draw : draws) {
        Area area;
        if (!draw.pane || draw.hidden || !box_on_screen(draw.min, draw.max, view_proj, picture, area)) continue;
        add(area);
        if (areas.size() <= kMaxPaneAreas) continue;
        // One too many: the two whose common rectangle holds the least besides them.
        size_t a = 0, b = 1;
        int64_t least = INT64_MAX;
        for (size_t i = 0; i < areas.size(); ++i) {
            for (size_t k = i + 1; k < areas.size(); ++k) {
                const int64_t more = areas[i].with(areas[k]).size() - areas[i].size() - areas[k].size();
                if (more < least) least = more, a = i, b = k;
            }
        }
        const Area both = areas[a].with(areas[b]);
        areas.erase(areas.begin() + static_cast<ptrdiff_t>(b));
        areas.erase(areas.begin() + static_cast<ptrdiff_t>(a));
        add(both);
    }
    std::vector<VkRect2D> out;
    for (const Area& a : areas) out.push_back({{a.x0, a.y0}, {static_cast<uint32_t>(a.x1 - a.x0), static_cast<uint32_t>(a.y1 - a.y0)}});
    return out;
}
