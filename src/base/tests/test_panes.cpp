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
