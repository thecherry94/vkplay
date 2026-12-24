// Where on the screen panes may be. Points on the boxes are projected one by
// one: whatever is on the screen must lie in one of the rectangles. And the
// sheets that light asks for: a point is on a sheet if it is on a triangle.
#include "base/camera.h"
#include "base/panes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <random>
#include <span>
#include <vector>

static int g_failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                               \
        }                                                               \
    } while (0)

static bool sound(const std::vector<VkRect2D>& areas, VkExtent2D picture)
{
    if (areas.size() > kMaxPaneAreas) return false;
    for (size_t i = 0; i < areas.size(); ++i) {
        const VkRect2D& a = areas[i];
        if (a.offset.x < 0 || a.offset.y < 0 || a.offset.x % 8 || a.offset.y % 8 || a.extent.width == 0 || a.extent.height == 0) return false;
        if (a.offset.x + a.extent.width > picture.width || a.offset.y + a.extent.height > picture.height) return false;
        for (size_t k = 0; k < i; ++k) {
            const VkRect2D& b = areas[k];
            const bool apart = a.offset.x + int(a.extent.width) <= b.offset.x || b.offset.x + int(b.extent.width) <= a.offset.x ||
                               a.offset.y + int(a.extent.height) <= b.offset.y || b.offset.y + int(b.extent.height) <= a.offset.y;
            if (!apart) return false;
        }
    }
    return true;
}

// ---- Sheets ----------------------------------------------------------------------

using Triangle = std::array<glm::vec3, 3>;

// A scene of panes, one object each. The last `moving` of them can move.
static ModelData panes_of(const std::vector<std::vector<Triangle>>& objects, uint32_t moving = 0)
{
    ModelData data;
    data.moving_instances = moving;
    for (const std::vector<Triangle>& triangles : objects) {
        Primitive p = {.first_index = uint32_t(data.indices.size()), .index_count = uint32_t(3 * triangles.size()), .first_vertex = uint32_t(data.vertices.size()),
                       .vertex_count = uint32_t(3 * triangles.size()), .material = uint32_t(data.materials.size())};
        for (const Triangle& t : triangles) {
            for (const glm::vec3& corner : t) {
                data.indices.push_back(uint32_t(data.vertices.size()) - p.first_vertex);
                data.vertices.push_back({.position = corner});
            }
        }
        MaterialData m;
        m.base_color = {0.9f, 0.5f, 0.2f, 1.0f};
        m.pane = 1.5f;
        data.materials.push_back(m);
        data.instances.push_back({.primitive = uint32_t(data.primitives.size())});
        data.primitives.push_back(p);
    }
    return data;
}

// Where a point is on a sheet, as panes_passed in pane_sheets.slang finds out; z: metres from it.
static glm::vec3 on_sheet(const PaneSheet& s, glm::vec3 point)
{
    const glm::vec4 p(point, 1.0f);
    return {glm::dot(s.across, p), glm::dot(s.up, p), glm::dot(s.off, p)};
}
static bool holds(const PaneSheet& s, glm::vec3 at)
{
    return std::min(at.x, at.y) >= 0 && std::max({at.x, at.y, s.picture.w * (at.x + at.y)}) <= 1 && std::abs(at.z) < 1e-3f;
}
static int sheets_there(const PaneSheets& panes, glm::vec3 point)
{
    int found = 0;
    for (uint32_t i = 0; i < panes.count.x; ++i) found += holds(panes.sheets[i], on_sheet(panes.sheets[i], point));
    return found;
}

static void test_sheets()
{
    std::mt19937 random(3);
    const auto number = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(random); };
    const auto place = [&](float size) { return glm::vec3(number(-size, size), number(-size, size), number(-size, size)); };
    const auto point_of = [&](const Triangle& t) {
        float b = number(0, 1), c = number(0, 1);
        if (b + c > 1) b = 1 - b, c = 1 - c;
        // Not on the very edge, where rounding decides.
        b = 0.01f + 0.97f * b, c = 0.01f + 0.97f * c;
        return t[0] + b * (t[1] - t[0]) + c * (t[2] - t[0]);
    };
    size_t halves = 0;
    for (int round = 0; round < 500; ++round) {
        // A parallelogram, whichever way its two triangles are written down; or a
        // quadrilateral that is none; or only a triangle.
        const float scale = round % 5 == 4 ? 200.0f : 1.0f;         // also far from the origin
        const glm::vec3 corner = place(5) * scale, u = place(2), v = place(2);
        if (glm::length(glm::cross(u, v)) < 0.3f) continue;
        const int kind = round % 3;
        const glm::vec3 opposite = corner + (kind == 1 ? 0.7f : 1.0f) * (u + v);
        std::vector<Triangle> triangles = {{corner, corner + u, opposite}};
        if (kind != 2) triangles.push_back({corner, opposite, corner + v});
        for (Triangle& t : triangles) {
            const int turn = std::uniform_int_distribution<int>(0, 5)(random);
            std::rotate(t.begin(), t.begin() + turn % 3, t.end());
            if (turn > 2) std::swap(t[0], t[1]);
        }
        const std::vector<PaneShape> shapes = pane_shapes(panes_of({triangles}));
        const PaneSheets panes = pane_sheets(shapes, {}, {});
        CHECK(panes.count.x == (kind == 1 ? 2u : 1u));
        halves += kind != 0;
        for (uint32_t i = 0; i < panes.count.x; ++i) {
            CHECK(panes.sheets[i].picture.w == (kind == 0 ? 0 : 1) && panes.sheets[i].picture.z == 0);
            CHECK(std::abs(glm::length(glm::vec3(panes.sheets[i].off)) - 1) < 1e-5f);
        }
        for (int i = 0; i < 50; ++i) {
            for (const Triangle& t : triangles) CHECK(sheets_there(panes, point_of(t)) == 1);
            // Beyond the edges, and off the plane.
            const float beyond = number(1.01f, 3);
            CHECK(sheets_there(panes, corner + beyond * u + number(0, 1) * v) == 0);
            CHECK(sheets_there(panes, corner - number(0.01f, 1) * v + number(0, 1) * u) == 0);
            CHECK(sheets_there(panes, point_of(triangles[0]) + 0.01f * glm::normalize(glm::cross(u, v))) == 0);
        }
        // The mistake loses half of a parallelogram.
        if (kind == 0) {
            const PaneSheets wrong = pane_sheets(shapes, {}, {}, kBreakHalfSheets);
            int lost = 0;
            for (int i = 0; i < 50; ++i) lost += sheets_there(wrong, corner + number(0.01f, 0.99f) * u + number(0.01f, 0.99f) * v) == 0;
            CHECK(lost > 5);
        }
    }
    CHECK(halves > 100);

    // What moves takes its sheet along; what is flattened, and what moves by a mistake alone, does not.
    const std::vector<Triangle> square = {{glm::vec3(0, 0, 0), {1, 0, 0}, {1, 1, 0}}, {glm::vec3(0, 0, 0), {1, 1, 0}, {0, 1, 0}}};
    const std::vector<PaneShape> two = pane_shapes(panes_of({square, square}, 1));
    GpuInstance there = {};
    there.world[0] = {0, 0, 2, 5}, there.world[1] = {0, 2, 0, 0}, there.world[2] = {-2, 0, 0, 0};       // turned, twice as large, 5 m to the right
    PaneSheets panes = pane_sheets(two, std::span(&there, 1), {});
    CHECK(panes.count.x == 2 && sheets_there(panes, {0.5f, 0.5f, 0}) == 1 && sheets_there(panes, {5, 1.8f, -1.8f}) == 1 && sheets_there(panes, {5, 1.8f, 0.2f}) == 0);
    CHECK(sheets_there(pane_sheets(two, std::span(&there, 1), {}, kBreakSheetsStay), {5, 1.8f, -1.8f}) == 0);
    there.world[0] = {0, 0, 0, 5};
    there.world[2] = {0, 0, 0, 0};
    CHECK(pane_sheets(two, std::span(&there, 1), {}).count.x == 1);

    ModelData wall = panes_of({square});
    wall.materials[0].pane = 0;
    CHECK(pane_shapes(wall).empty());

    // A picture on it: the same coordinate as on the triangles. If the two
    // halves show different parts of it, they are two sheets.
    ModelData painted = panes_of({square});
    painted.materials[0].tex_base_color = 0;
    const auto coordinate = [](glm::vec3 p) { return glm::vec2(0.3f + 2 * p.x - p.y, 0.1f - 0.5f * p.x + 3 * p.y); };
    for (ModelVertex& v : painted.vertices) v.u = coordinate(v.position).x, v.v = coordinate(v.position).y;
    panes = pane_sheets(pane_shapes(painted), {}, {});
    CHECK(panes.count.x == 1);
    for (int i = 0; i < 50; ++i) {
        const PaneSheet& s = panes.sheets[0];
        const glm::vec3 point(number(0, 1), number(0, 1), 0), at = on_sheet(s, point);
        CHECK(glm::distance(glm::vec2(s.picture) + at.x * glm::vec2(s.edges) + at.y * glm::vec2(s.edges.z, s.edges.w), coordinate(point)) < 1e-4f);
    }
    painted.vertices.back().u += 0.5f;
    CHECK(pane_shapes(painted).size() == 2);
}

// A street with a pane on either side every 3 m: far too many. Who walks along it
// has the light of the closest right, and none changes before his eyes.
static void test_choice()
{
    std::vector<std::vector<Triangle>> street;
    for (int i = 0; i < 200; ++i) {
        const glm::vec3 at = {i % 2 ? 2.5f : -2.5f, 1, 1.5f * float(i)}, up = {0, 1, 0}, along = {0, 0, i % 3 ? 1.0f : 2.0f};
        street.push_back({{at, at + along, at + along + up}, {at, at + along + up, at + up}});
    }
    const std::vector<PaneShape> shapes = pane_shapes(panes_of(street));
    CHECK(shapes.size() == 200);
    // What each pane does to light, whichever place in the list it has.
    const auto shares = [&](float z, uint32_t mistake) {
        const PaneSheets panes = pane_sheets(shapes, {}, {0.4f, 1.6f, z}, mistake);
        CHECK(panes.count.x >= 8 && panes.count.x <= kMaxPaneSheets);
        std::vector<float> all(shapes.size());
        for (uint32_t i = 0; i < panes.count.x; ++i) {
            CHECK(panes.share[i] >= 0 && panes.share[i] <= 1);
            all[size_t(panes.sheets[i].picture.z)] = panes.share[i];        // in panes_of each has a material of its own
        }
        return all;
    };
    const auto largest_step = [&](uint32_t mistake) {
        float largest = 0;
        std::vector<float> before = shares(100, mistake);
        for (float z = 100; z < 106; z += 0.02f) {                          // 1.2 m/s at 60 pictures per second
            const std::vector<float> now = shares(z, mistake);
            for (size_t i = 0; i < now.size(); ++i) {
                largest = std::max(largest, std::abs(now[i] - before[i]));
                if (std::abs(shapes[i].corner.z - z) < 5) CHECK(now[i] == 1);       // the ones beside him
            }
            before = now;
        }
        return largest;
    };
    const float smooth = largest_step(0), pops = largest_step(kBreakPanesPop);
    std::printf("the share of a pane changes by at most %.3f from one picture to the next; if it came and went at once, by %.0f\n", smooth, pops);
    CHECK(smooth < 0.05f && pops == 1);
    // Before the end of the street only the first ones matter, from far away none.
    const PaneSheets before = pane_sheets(shapes, {}, {0, 1.6f, -8}), away = pane_sheets(shapes, {}, {0, 1.6f, -100});
    CHECK(before.count.x > 0 && before.count.x < 8 && away.count.x == 0);
    // As many as there is room for: nothing to choose, wherever one stands.
    const PaneSheets few = pane_sheets(std::span(shapes).first(kMaxPaneSheets), {}, {0, 0, 1e6f});
    for (uint32_t i = 0; i < few.count.x; ++i) CHECK(few.share[i] == 1);
    CHECK(few.count.x == kMaxPaneSheets);
}

int main()
{
    std::mt19937 random(7);
    const auto number = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(random); };
    const VkExtent2D picture = {1283, 719};
    size_t inside = 0, covered = 0, whole = 0;
    for (int round = 0; round < 400; ++round) {
        const CameraPose pose = {.position = {number(-3, 3), number(0, 3), number(-3, 3)}, .yaw = number(-180, 180), .pitch = number(-80, 80)};
        const glm::mat4 view_proj = camera_projection(pose.fov_y, float(picture.width) / float(picture.height)) * camera_view(pose);
        // Few or many, flat or not, some around the camera itself.
        std::vector<ModelDraw> draws(1 + round % 40);
        for (ModelDraw& d : draws) {
            const glm::vec3 middle = {number(-15, 15), number(-3, 6), number(-15, 15)}, size = {number(0, 2), number(0, 2), round % 3 ? 0.0f : number(0, 2)};
            d.pane = true;
            d.min = round % 10 ? middle - size : pose.position - size;
            d.max = round % 10 ? middle + size : pose.position + size;
        }
        const std::vector<VkRect2D> areas = pane_areas(draws, view_proj, picture);
        CHECK(sound(areas, picture));
        for (const VkRect2D& a : areas) covered += size_t{a.extent.width} * a.extent.height;
        whole += size_t{picture.width} * picture.height;
        for (const ModelDraw& d : draws) {
            for (int i = 0; i < 200; ++i) {
                const glm::vec3 point = {number(d.min.x, std::nextafter(d.max.x, 1e9f)), number(d.min.y, std::nextafter(d.max.y, 1e9f)), number(d.min.z, std::nextafter(d.max.z, 1e9f))};
                const glm::vec4 clip = view_proj * glm::vec4(point, 1);
                if (clip.w < 0.1f) continue;                     // before the near plane
                const glm::vec2 at = (glm::vec2(clip) / clip.w * 0.5f + 0.5f) * glm::vec2(picture.width, picture.height);
                if (at.x < 0 || at.y < 0 || at.x >= picture.width || at.y >= picture.height) continue;
                ++inside;
                bool held = false;
                for (const VkRect2D& a : areas) {
                    held = held || (at.x >= a.offset.x && at.y >= a.offset.y && at.x < a.offset.x + int(a.extent.width) && at.y < a.offset.y + int(a.extent.height));
                }
                if (held) continue;
                CHECK(!"a pane outside the rectangles");
                return 1;
            }
        }
    }
    CHECK(inside > 10000);
    test_sheets();
    test_choice();

    // Only panes count, and only those that are shown.
    const CameraPose pose = {.position = {0, 0, 5}};
    const glm::mat4 view_proj = camera_projection(pose.fov_y, 1.0f) * camera_view(pose);
    ModelDraw d = {.min = glm::vec3(-0.1f), .max = glm::vec3(0.1f)};
    CHECK(pane_areas(std::vector{d}, view_proj, {512, 512}).empty());
    d.pane = true;
    const std::vector<VkRect2D> one = pane_areas(std::vector{d}, view_proj, {512, 512});
    CHECK(one.size() == 1 && one[0].extent.width < 48 && one[0].extent.height < 48);
    d.hidden = true;
    CHECK(pane_areas(std::vector{d}, view_proj, {512, 512}).empty());
    d.hidden = false;
    d.min.z = d.max.z = 9;                                      // behind the camera
    CHECK(pane_areas(std::vector{d}, view_proj, {512, 512}).empty());
    std::printf("%zu points of panes in view; the rectangles cover %.0f %% of the pictures\ntests of panes %s\n", inside, 100.0 * double(covered) / double(whole),
                g_failures ? "FAILED" : "passed");
    return g_failures;
}
