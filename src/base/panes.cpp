#include "base/panes.h"

#include "base/log.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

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

struct Corner {
    glm::vec3 at;
    glm::vec2 uv;
};
using Corners = std::array<Corner, 3>;

// Whether two triangles are the halves of one parallelogram, with one picture
// that runs on from the one into the other. If so, the first is turned to begin
// at the corner that the second does not have.
bool completes(Corners& t, const Corners& other)
{
    for (int i = 0; i < 3; ++i) {
        const Corner a = t[i], b = t[(i + 1) % 3], c = t[(i + 2) % 3], fourth = {b.at + c.at - a.at, b.uv + c.uv - a.uv};
        const float close = 1e-4f * (glm::distance(a.at, b.at) + glm::distance(a.at, c.at));
        const float close_uv = 1e-4f * (glm::distance(a.uv, b.uv) + glm::distance(a.uv, c.uv));
        const auto same = [&](const Corner& p, const Corner& q) { return glm::distance(p.at, q.at) <= close && glm::distance(p.uv, q.uv) <= close_uv; };
        for (int k = 0; k < 3; ++k) {
            const Corner next = other[(k + 1) % 3], last = other[(k + 2) % 3];
            if (!same(other[k], fourth) || !((same(next, b) && same(last, c)) || (same(next, c) && same(last, b)))) continue;
            t = {a, b, c};
            return true;
        }
    }
    return false;
}

}   // namespace

// book-begin: pane-shapes
std::vector<PaneShape> pane_shapes(const ModelData& data)
{
    std::vector<PaneShape> shapes;
    const size_t first_moving = data.instances.size() - data.moving_instances, first_bent = data.instances.size() - data.skinned.size();
    bool bent = false;
    for (size_t number = 0; number < data.instances.size(); ++number) {
        const glm::mat4& world = data.instances[number].world;
        const Primitive& p = data.primitives[data.instances[number].primitive];
        const MaterialData& m = data.materials[p.material];
        if (!(m.pane > 0.0f) || data.instances[number].reserved) continue;       // what comes later mirrors and is looked through, but takes nothing from the light that passes it
        if (number >= first_bent) {             // only the GPU knows its corners
            bent = true;
            continue;
        }
        const auto triangle = [&](uint32_t first) {
            Corners out;
            for (uint32_t k = 0; k < 3; ++k) {
                const ModelVertex& v = data.vertices[p.first_vertex + data.indices[p.first_index + first + k]];
                out[k] = {v.position, m.tex_base_color >= 0 ? glm::vec2(v.u, v.v) : glm::vec2(0.0f)};
            }
            return out;
        };
        for (uint32_t i = 0; i + 3 <= p.index_count; i += 3) {
            Corners c = triangle(i);
            // Whoever writes a rectangle writes its two triangles one after the other.
            const bool whole = i + 6 <= p.index_count && completes(c, triangle(i + 3));
            if (whole) i += 3;
            PaneShape s = {.corner = c[0].at, .edge1 = c[1].at - c[0].at, .edge2 = c[2].at - c[0].at,
                           .picture = {c[0].uv, static_cast<float>(p.material), whole ? 0.0f : 1.0f}, .edges = {c[1].uv - c[0].uv, c[2].uv - c[0].uv}};
            const glm::vec3 edge1 = glm::mat3(world) * s.edge1, edge2 = glm::mat3(world) * s.edge2;
            if (number >= first_moving) s.moving = static_cast<uint32_t>(number - first_moving);
            else s.corner = world * glm::vec4(s.corner, 1.0f), s.edge1 = edge1, s.edge2 = edge2;
            shapes.push_back(s);
        }
    }
    if (bent) log_warn("panes that a skin bends take no light from what is behind them");
    if (shapes.size() > kMaxPaneSheets) log_info("panes in {} pieces: light asks for the {} that matter most to the camera", shapes.size(), kMaxPaneSheets);
    return shapes;
}
// book-end: pane-shapes

PaneInWorld pane_in_world(const PaneShape& shape, std::span<const GpuInstance> moving)
{
    glm::dmat4 world(1.0);
    if (shape.moving < moving.size()) {
        const glm::vec4* rows = moving[shape.moving].world;
        world = glm::transpose(glm::dmat4(rows[0], rows[1], rows[2], glm::dvec4(0, 0, 0, 1)));
    }
    return {world * glm::dvec4(shape.corner, 1.0), glm::dmat3(world) * glm::dvec3(shape.edge1), glm::dmat3(world) * glm::dvec3(shape.edge2)};
}

namespace {

// book-begin: choose-panes
// The panes that matter most to somebody at `eye`: those that cover most of what one
// sees all round. As one walks, others take the place of the last ones. So that
// nobody sees a window change, the last ones do only part of what they do, the less the closer
// they come to being left out: a pane comes and goes with nothing.
struct Chosen {
    size_t shape;
    double covers;          // of all directions, roughly: 1 if one stands before it
    float share;
};
std::vector<Chosen> choose_panes(std::span<const PaneShape> shapes, std::span<const GpuInstance> moving, glm::vec3 eye, uint32_t mistake)
{
    std::vector<Chosen> chosen;
    for (size_t i = 0; i < shapes.size(); ++i) {
        const auto [corner, a, b] = pane_in_world(shapes[i], moving);
        const double area = glm::length(glm::cross(a, b)) * (shapes[i].picture.w > 0 ? 0.5 : 1.0);
        const glm::dvec3 way = corner + 0.5 * (a + b) - glm::dvec3(eye);
        const double covers = area / (glm::dot(way, way) + area);
        if (area > 1e-12 && std::isfinite(covers)) chosen.push_back({i, covers, 1.0f});        // else flattened: nothing passes it
    }
    if (chosen.size() <= kMaxPaneSheets) return chosen;
    std::ranges::nth_element(chosen, chosen.begin() + kMaxPaneSheets, std::ranges::greater(), &Chosen::covers);
    const double left_out = std::max(chosen[kMaxPaneSheets].covers, kLeastPaneCovers);
    chosen.resize(kMaxPaneSheets);
    std::erase_if(chosen, [&](const Chosen& c) { return c.covers <= left_out; });
    std::ranges::sort(chosen, {}, &Chosen::shape);                          // the order of the file, whatever the choice
    for (Chosen& c : chosen) c.share = mistake == kBreakPanesPop ? 1.0f : static_cast<float>(std::clamp(c.covers / left_out - 1, 0.0, 1.0));
    return chosen;
}
// book-end: choose-panes

}   // namespace

// book-begin: into-sheets
PaneSheets pane_sheets(std::span<const PaneShape> shapes, std::span<const GpuInstance> moving, glm::vec3 eye, uint32_t mistake)
{
    PaneSheets out;
    if (mistake == kBreakSheetsStay) moving = {};
    for (const Chosen& chosen : choose_panes(shapes, moving, eye, mistake)) {
        const PaneShape& s = shapes[chosen.shape];
        const auto [corner, a, b] = pane_in_world(s, moving);
        const double area = glm::length(glm::cross(a, b));
        // The inverse of the matrix that has the two edges and the normal as its columns.
        const glm::dvec3 off = glm::cross(a, b) / area, across = glm::cross(b, off) / area, up = glm::cross(off, a) / area;
        const auto row = [&](glm::dvec3 r) { return glm::vec4(glm::dvec4(r, -glm::dot(r, corner))); };
        glm::vec4 picture = s.picture;
        if (mistake == kBreakHalfSheets) picture.w = 1.0f;
        out.share[out.count.x] = mistake == kBreakPanesNoShare ? 0.0f : chosen.share;
        out.sheets[out.count.x++] = {row(across), row(up), row(off), picture, s.edges};
    }
    return out;
}
// book-end: into-sheets

bool pane_area(glm::vec3 min, glm::vec3 max, const glm::mat4& view_proj, VkExtent2D picture, VkRect2D& out)
{
    Area a;
    if (!box_on_screen(min, max, view_proj, picture, a)) return false;
    out = {{a.x0, a.y0}, {static_cast<uint32_t>(a.x1 - a.x0), static_cast<uint32_t>(a.y1 - a.y0)}};
    return true;
}

namespace {

std::vector<VkRect2D> areas_of(bool ModelDraw::* kind, std::span<const ModelDraw> draws, const glm::mat4& view_proj, VkExtent2D picture)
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
        if (!(draw.*kind) || draw.hidden || !box_on_screen(draw.min, draw.max, view_proj, picture, area)) continue;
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

}   // namespace

std::vector<VkRect2D> pane_areas(std::span<const ModelDraw> draws, const glm::mat4& view_proj, VkExtent2D picture) { return areas_of(&ModelDraw::pane, draws, view_proj, picture); }
std::vector<VkRect2D> clear_areas(std::span<const ModelDraw> draws, const glm::mat4& view_proj, VkExtent2D picture) { return areas_of(&ModelDraw::clear, draws, view_proj, picture); }
std::vector<VkRect2D> pool_areas(std::span<const ModelDraw> draws, const glm::mat4& view_proj, VkExtent2D picture) { return areas_of(&ModelDraw::pool, draws, view_proj, picture); }
