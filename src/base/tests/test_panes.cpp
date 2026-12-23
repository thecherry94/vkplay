// Where on the screen panes may be. Points on the boxes are projected one by
// one: whatever is on the screen must lie in one of the rectangles.
#include "base/camera.h"
#include "base/panes.h"

#include <cmath>
#include <cstdio>
#include <random>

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
    // Boxes in the world: each pane lies in one of them, with a little to spare on
    // all sides, since a pane has no thickness and the shader computes in 32 bits.
    double held_alone = 0;
    for (int round = 0; round < 200; ++round) {
        const float scale = round % 5 == 4 ? 1000.0f : 1.0f;             // also far from the origin
        std::vector<ModelDraw> draws(static_cast<size_t>(round) % 40);
        for (ModelDraw& d : draws) {
            const glm::vec3 middle = glm::vec3(number(-15, 15), number(-3, 6), number(-15, 15)) * scale, size = {number(0, 2), number(0, 2), 0};
            d.pane = true;
            d.min = middle - size;
            d.max = middle + size;
        }
        const PaneBoxes boxes = pane_boxes(draws);
        const size_t count = static_cast<size_t>(boxes.lo[0].w);
        CHECK(count <= kMaxPaneBoxes && count == std::min(draws.size(), kMaxPaneBoxes));
        for (const ModelDraw& d : draws) {
            bool inside_one = false, with_small_ones = false;
            const PaneBoxes small = pane_boxes(draws, false, kBreakSmallBoxes);
            const float spare = 0.0009f + 4e-6f * scale;
            for (size_t i = 0; i < count; ++i) {
                inside_one = inside_one || (glm::all(glm::lessThanEqual(glm::vec3(boxes.lo[i]), d.min - spare)) && glm::all(glm::greaterThanEqual(glm::vec3(boxes.hi[i]), d.max + spare)));
                with_small_ones = with_small_ones || (glm::all(glm::lessThanEqual(glm::vec3(small.lo[i]), d.min)) && glm::all(glm::greaterThanEqual(glm::vec3(small.hi[i]), d.max)));
            }
            CHECK(inside_one);
            held_alone += draws.size() <= kMaxPaneBoxes && !with_small_ones;
        }
        const PaneBoxes all = pane_boxes(draws, true);
        CHECK(all.lo[0].w == 1 && all.lo[0].x < -1e15f && all.hi[0].z > 1e15f);
    }
    CHECK(held_alone > 0);                                               // the mistake is one
    // A pane that has moved takes its box along; one that is hidden needs none.
    ModelDraw moving = {.pane = true, .min = {0, 0, 0}, .max = {1, 1, 0}};
    moving.min.x += 5, moving.max.x += 5;
    CHECK(pane_boxes(std::vector{moving}).lo[0].x > 4.9f && pane_boxes(std::vector{moving}).hi[0].x > 6);
    moving.hidden = true;
    CHECK(pane_boxes(std::vector{moving}).lo[0].w == 0);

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
