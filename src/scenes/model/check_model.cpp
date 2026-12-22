// Test tool: check a screenshot of assets/models/test_scene.gltf.
//   check_model <file.png> <x,y,z,yaw,pitch> <lit|roughness|metallic>
// Assertions are about points in the world; the renderer's camera maths
// finds their pixels. What stands where: tools/make_test_model.cpp.
#include "base/camera.h"
#include "base/image_io.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

struct Color {
    float r, g, b;
    float lum() const { return 0.299f * r + 0.587f * g + 0.114f * b; }
};

int g_failures = 0;
uint32_t g_width = 0, g_height = 0;
std::vector<uint8_t> g_pixels;
glm::mat4 g_view_proj;

// Mean of the 3x3 pixels around where a world point lands.
Color at(const char* what, glm::vec3 world)
{
    const glm::vec4 clip = g_view_proj * glm::vec4(world, 1.0f);
    const int x = static_cast<int>(std::floor((clip.x / clip.w * 0.5f + 0.5f) * static_cast<float>(g_width)));
    const int y = static_cast<int>(std::floor((clip.y / clip.w * 0.5f + 0.5f) * static_cast<float>(g_height)));
    if (clip.w <= 0 || x < 1 || y < 1 || x + 1 >= static_cast<int>(g_width) || y + 1 >= static_cast<int>(g_height)) {
        std::printf("FAIL %s is not in the image\n", what);
        ++g_failures;
        return {};
    }
    Color c = {};
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const uint8_t* p = &g_pixels[(static_cast<size_t>(y + dy) * g_width + static_cast<size_t>(x + dx)) * 4];
            c.r += p[0] / 9.0f;
            c.g += p[1] / 9.0f;
            c.b += p[2] / 9.0f;
        }
    }
    std::printf("  %-34s (%4d,%4d)  %3.0f %3.0f %3.0f\n", what, x, y, c.r, c.g, c.b);
    return c;
}

void expect(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        ++g_failures;
    }
}

const glm::vec3 kSmoothGold = {-3.0f, 0.5f, 0}, kRoughGold = {-1.8f, 0.5f, 0}, kSmoothRed = {-0.6f, 0.5f, 0},
                kRoughRed = {0.6f, 0.5f, 0}, kPlain = {1.8f, 0.5f, 0};

void check_lit(const CameraPose& pose)
{
    // The sun: model_scene.cpp's default.
    const glm::vec3 to_sun = glm::normalize(glm::vec3(0.6f, 0.6f, 0.55f));
    // Where a sphere mirrors the sun into the camera.
    const auto highlight = [&](glm::vec3 centre) {
        return centre + 0.5f * glm::normalize(to_sun + glm::normalize(pose.position - centre));
    };
    const auto front = [&](glm::vec3 centre) { return centre + 0.5f * glm::normalize(pose.position - centre); };

    const Color gold = at("smooth gold, front", front(kSmoothGold));
    expect(gold.r > gold.b * 1.3f, "gold reflects its own colour");
    const Color gold_hl = at("smooth gold, highlight", highlight(kSmoothGold));
    const Color rough_gold_hl = at("rough gold, highlight", highlight(kRoughGold));
    expect(gold_hl.lum() > rough_gold_hl.lum() + 20, "smooth metal has the brighter highlight");

    const Color red_hl = at("smooth red, highlight", highlight(kSmoothRed));
    const Color rough_red_hl = at("rough red, highlight", highlight(kRoughRed));
    expect(red_hl.b > 180, "a non-metal's highlight has the light's colour, not the surface's");
    expect(rough_red_hl.r > rough_red_hl.b * 1.5f, "a rough non-metal shows its colour even there");
    const Color plain = at("no material, front", front(kPlain));
    expect(plain.lum() > 40, "an object without a material is visible");

    // Normal map, quarters leaning: upper right / left, lower up / down.
    // The sun stands to the upper right.
    const auto quarter = [](float x, float dx, float dy) { return glm::vec3(x + dx, 2.0f + dy, 0.0f); };
    const Color right = at("normal map, leaning right", quarter(-1.8f, -0.25f, 0.25f));
    const Color left = at("normal map, leaning left", quarter(-1.8f, 0.25f, 0.25f));
    const Color up = at("normal map, leaning up", quarter(-1.8f, -0.25f, -0.25f));
    const Color down = at("normal map, leaning down", quarter(-1.8f, 0.25f, -0.25f));
    expect(right.lum() > left.lum() + 25, "normal map: x points along growing u");
    expect(up.lum() > down.lum() + 25, "normal map: green points up");

    // Mirrored in x: what leaned left now leans right and sits on the left.
    const Color m_right = at("mirrored, now leaning right", quarter(1.8f, -0.25f, 0.25f));
    const Color m_left = at("mirrored, now leaning left", quarter(1.8f, 0.25f, 0.25f));
    const Color m_down = at("mirrored, leaning down", quarter(1.8f, -0.25f, -0.25f));
    const Color m_up = at("mirrored, leaning up", quarter(1.8f, 0.25f, -0.25f));
    expect(std::abs(m_right.lum() - right.lum()) < 6 && std::abs(m_left.lum() - left.lum()) < 6,
           "a mirrored object is lit like an unmirrored one (x)");
    expect(std::abs(m_up.lum() - up.lum()) < 6 && std::abs(m_down.lum() - down.lum()) < 6,
           "a mirrored object is lit like an unmirrored one (y)");

    const Color solid = at("holes, solid cell", {-0.375f, 2.375f, 0});
    const Color hole = at("holes, hole", {-0.125f, 2.375f, 0});
    expect(solid.b > solid.r * 1.3f && solid.b > solid.g * 1.3f, "the solid cells are blue");
    expect(hole.g > hole.r * 1.5f && hole.g > hole.b * 1.5f, "the glowing square shows through the holes");

    const Color ground = at("ground", {0, 0, 2.5f});
    expect(ground.lum() > 60 && ground.lum() < 220, "the ground is lit and not burnt out");
}

}   // namespace

int main(int argc, char** argv)
{
    CameraPose pose;
    if (argc != 4 || !parse_camera_pose(argv[2], pose)) {
        std::printf("usage: check_model <file.png> <x,y,z,yaw,pitch> <lit|roughness|metallic>\n");
        return 2;
    }
    if (!read_image(argv[1], g_width, g_height, g_pixels)) return 1;
    g_view_proj = camera_projection(pose.fov_y, static_cast<float>(g_width) / static_cast<float>(g_height)) * camera_view(pose);

    const std::string mode = argv[3];
    if (mode == "lit") {
        check_lit(pose);
    } else {
        // Debug views show the material value itself. 0.8 is stored as 231,
        // 0.15 as 108. The rough gold's values come from a texture whose
        // unused red channel holds 1, so mixed-up channels are caught.
        const Color smooth = at("smooth gold", kSmoothGold + glm::vec3(0, 0, 0.5f));
        const Color rough = at("rough gold", kRoughGold + glm::vec3(0, 0, 0.5f));
        const Color red = at("smooth red", kSmoothRed + glm::vec3(0, 0, 0.5f));
        if (mode == "roughness") {
            expect(std::abs(smooth.r - 108) <= 3 && std::abs(rough.r - 231) <= 3, "roughness 0.15 and, from the texture, 0.8");
        } else {
            expect(smooth.r > 250 && rough.r > 250 && red.r < 5, "metalness 1, from the texture 1, and 0");
        }
    }
    if (g_failures == 0) std::printf("image ok (%s)\n", mode.c_str());
    return g_failures == 0 ? 0 : 1;
}
