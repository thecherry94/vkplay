// Test tool: check a screenshot of the `shapes` scene.
//   check_shapes <file.png> <width> <height> <x,y,z,yaw,pitch> <start|back|mips>
//
// The assertions are made about points in the world ("this spot on the
// sphere must look red"), not about pixel positions. The tool uses the
// renderer's own camera maths to find the pixel a world point lands on, so
// it works for any image size and camera pose.
#include "base/camera.h"
#include "base/image_io.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

struct Color {
    float r, g, b;
};

int g_failures = 0;
uint32_t g_width = 0, g_height = 0;
std::vector<uint8_t> g_pixels;
glm::mat4 g_view_proj;

// The scene, as shapes_scene.cpp builds it.
const glm::vec3 kSphereCentre = {0.6f, 0.5f, -1.0f};
const float kSphereRadius = 0.5f;

float luminance(Color c)
{
    return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
}

bool red_dominant(Color c)
{
    return c.r > 1.5f * c.g && c.r > 1.5f * c.b;
}

bool is_sky(Color c)
{
    return c.b > c.r + 20.0f;
}

Color pixel(int x, int y)
{
    x = std::clamp(x, 0, static_cast<int>(g_width) - 1);
    y = std::clamp(y, 0, static_cast<int>(g_height) - 1);
    const uint8_t* p = &g_pixels[(static_cast<size_t>(y) * g_width + static_cast<size_t>(x)) * 4];
    return {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
}

// Where a world point lands in the image. Fails the run if it is off screen.
bool project(glm::vec3 world, int& x, int& y)
{
    const glm::vec4 clip = g_view_proj * glm::vec4(world, 1.0f);
    if (clip.w <= 0.0f) return false;
    const glm::vec3 ndc = glm::vec3(clip) / clip.w;
    x = static_cast<int>(std::floor((ndc.x * 0.5f + 0.5f) * static_cast<float>(g_width)));
    y = static_cast<int>(std::floor((ndc.y * 0.5f + 0.5f) * static_cast<float>(g_height)));
    return x >= 1 && y >= 1 && x < static_cast<int>(g_width) - 1 && y < static_cast<int>(g_height) - 1;
}

// Colour at a world point: the mean of the 3x3 pixels around where it lands.
Color at(const char* what, glm::vec3 world)
{
    int x = 0, y = 0;
    if (!project(world, x, y)) {
        std::printf("FAIL %s: world point (%.2f, %.2f, %.2f) is not in the image\n", what, world.x, world.y, world.z);
        ++g_failures;
        return {};
    }
    Color sum = {};
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const Color c = pixel(x + dx, y + dy);
            sum.r += c.r;
            sum.g += c.g;
            sum.b += c.b;
        }
    }
    const Color mean = {sum.r / 9.0f, sum.g / 9.0f, sum.b / 9.0f};
    std::printf("  %-34s pixel (%4d, %4d)  colour (%3.0f, %3.0f, %3.0f)\n", what, x, y, mean.r, mean.g, mean.b);
    return mean;
}

void expect(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        ++g_failures;
    }
}

bool close_to(Color c, float r, float g, float b, float tolerance)
{
    return std::fabs(c.r - r) <= tolerance && std::fabs(c.g - g) <= tolerance && std::fabs(c.b - b) <= tolerance;
}

// Centre of a cell of the 8x8 grid texture on the cube's front face: column
// 0 is the left one, row 0 the top one.
glm::vec3 cube_front_cell(int column, int row)
{
    return {-0.5f + (static_cast<float>(column) + 0.5f) / 8.0f, 1.0f - (static_cast<float>(row) + 0.5f) / 8.0f, 0.5f};
}

glm::vec3 on_sphere(glm::vec3 direction)
{
    return kSphereCentre + kSphereRadius * glm::normalize(direction);
}

// From the scene's own start pose (or any pose in front of the cube).
void check_start()
{
    expect(is_sky(pixel(static_cast<int>(g_width) / 2, 2)), "the top of the image is sky");

    // Two neighbouring one-metre squares of the ground, in front of the cube.
    const Color square_a = at("ground square (-0.5, 0, 1.5)", {-0.5f, 0.0f, 1.5f});
    const Color square_b = at("ground square (0.5, 0, 1.5)", {0.5f, 0.0f, 1.5f});
    expect(std::fabs(luminance(square_a) - luminance(square_b)) > 40.0f,
           "neighbouring ground squares differ (checker texture, repeated)");
    expect(!is_sky(square_a) && !is_sky(square_b), "the ground is not sky-coloured");
    // The values, not just the difference. The squares are stored as 200 and
    // 80 (sRGB); the ground faces up and is lit at 0.2 + 0.8 * 0.727 = 0.78.
    // In linear light that gives 179 and 71. A texture read without sRGB
    // decoding gives 205 and 136 instead.
    expect(close_to(square_a, 179, 179, 179, 5), "the light ground square is (179, 179, 179)");
    expect(close_to(square_b, 71, 71, 71, 5), "the dark ground square is (71, 71, 71)");

    // Across the cube's front face: white grid lines and coloured cells. The
    // row runs through the middle of a row of cells (cells are 1/8 m high);
    // at exactly half height it would run along a white line.
    const float row_y = 0.5f + 0.0625f;
    float darkest = 255.0f, brightest = 0.0f;
    bool any_red = false;
    for (int i = 0; i <= 60; ++i) {
        const float x = -0.45f + 0.9f * static_cast<float>(i) / 60.0f;
        int px = 0, py = 0;
        if (!project({x, row_y, 0.5f}, px, py)) {
            expect(false, "the cube's front face is in the image");
            break;
        }
        const Color c = pixel(px, py);
        darkest = std::min(darkest, luminance(c));
        brightest = std::max(brightest, luminance(c));
        any_red = any_red || red_dominant(c);
    }
    std::printf("  cube front face luminance          %.0f .. %.0f\n", darkest, brightest);
    expect(brightest - darkest > 60.0f, "the cube's front face shows the grid texture (lines and cells)");
    expect(!any_red, "nothing red on the cube's front face");

    // The texture is the right way round: green grows with u (to the right),
    // blue with v (downwards). The top-left cell is stored as (40, 80, 120);
    // the front face is lit at 0.2 + 0.8 * 0.582 = 0.665, which gives
    // (32, 65, 99).
    const Color top_left = at("cube cell, top left", cube_front_cell(0, 0));
    expect(close_to(top_left, 32, 65, 99, 5), "the cube's top-left cell is (32, 65, 99)");
    const Color left = at("cube cell, left", cube_front_cell(1, 3));
    const Color right = at("cube cell, right", cube_front_cell(6, 3));
    expect(right.g > left.g + 30.0f, "on the cube, green grows from left to right");
    const Color upper = at("cube cell, upper", cube_front_cell(3, 1));
    const Color lower = at("cube cell, lower", cube_front_cell(3, 6));
    expect(lower.b > upper.b + 20.0f, "on the cube, blue grows from top to bottom");

    // Depth: the cube is in front of the left part of the sphere.
    expect(!red_dominant(at("sphere point behind the cube", on_sphere({-0.6f, 0.0f, 0.8f}))),
           "the cube hides the sphere where it is in front of it");
    expect(red_dominant(at("sphere point beside the cube", on_sphere({0.7f, 0.4f, 0.6f}))),
           "the sphere is visible (and red) beside the cube");

    // Light: the sun is up and to the right-front.
    const Color lit = at("sphere, facing the sun", on_sphere({0.3f, 0.9f, 0.3f}));
    const Color dim = at("sphere, turned away", on_sphere({0.7f, -0.4f, 0.6f}));
    expect(luminance(lit) > luminance(dim) + 25.0f, "the sunward side of the sphere is brighter");
}

// From behind (the -Z side): now the sphere is in front of the cube.
void check_back()
{
    expect(red_dominant(at("sphere, nearest point", {0.6f, 0.5f, -1.5f})), "the sphere is visible from behind");
    expect(red_dominant(at("cube point behind the sphere", {0.4f, 0.5f, -0.5f})),
           "the sphere hides the cube where it is in front of it");
    expect(!red_dominant(at("cube point beside the sphere", {-0.3f, 0.5f, -0.5f})),
           "the cube's back face is visible beside the sphere");
}

// From far above with a tiny image: each pixel covers several ground
// squares. With a mip chain they blend into one even grey; without, each
// pixel picks whichever square its centre hits.
void check_mips()
{
    const int cx = static_cast<int>(g_width) / 2, cy = static_cast<int>(g_height) / 2;
    Color lo = {255, 255, 255}, hi = {0, 0, 0};
    bool sky = false;
    for (int y = cy - 1; y <= cy + 1; ++y) {
        for (int x = cx - 1; x <= cx + 1; ++x) {
            const Color c = pixel(x, y);
            std::printf("  pixel (%d, %d)  colour (%3.0f, %3.0f, %3.0f)\n", x, y, c.r, c.g, c.b);
            lo = {std::min(lo.r, c.r), std::min(lo.g, c.g), std::min(lo.b, c.b)};
            hi = {std::max(hi.r, c.r), std::max(hi.g, c.g), std::max(hi.b, c.b)};
            sky = sky || is_sky(c);
        }
    }
    expect(!sky, "the centre of the image is ground, not sky");
    expect(hi.r - lo.r <= 10.0f && hi.g - lo.g <= 10.0f && hi.b - lo.b <= 10.0f,
           "distant ground is one even colour (texture minified through its mip chain)");
    // And it is the right colour: the mean of the two squares in linear
    // light, lit at 0.78, is 139. Averaging the stored values gives 125;
    // levels made without filtering give 179 or 71.
    expect(close_to(pixel(cx, cy), 139, 139, 139, 4), "distant ground is the linear-light mean (139, 139, 139)");
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 6) {
        std::printf("usage: check_shapes <file.png> <width> <height> <x,y,z,yaw,pitch> <start|back|mips>\n");
        return 2;
    }
    const uint32_t want_w = static_cast<uint32_t>(std::atoi(argv[2]));
    const uint32_t want_h = static_cast<uint32_t>(std::atoi(argv[3]));
    const std::string mode = argv[5];

    CameraPose pose;
    if (!parse_camera_pose(argv[4], pose)) {
        std::printf("FAIL '%s' is not a camera pose\n", argv[4]);
        return 2;
    }
    if (!read_image(argv[1], g_width, g_height, g_pixels)) return 1;
    if (g_width != want_w || g_height != want_h) {
        std::printf("FAIL size is %ux%u, expected %ux%u\n", g_width, g_height, want_w, want_h);
        return 1;
    }
    const float aspect = static_cast<float>(g_width) / static_cast<float>(g_height);
    g_view_proj = camera_projection(pose.fov_y, aspect) * camera_view(pose);

    if (mode == "start") {
        check_start();
    } else if (mode == "back") {
        check_back();
    } else if (mode == "mips") {
        check_mips();
    } else {
        std::printf("FAIL unknown mode '%s'\n", mode.c_str());
        return 2;
    }

    if (g_failures == 0) std::printf("image ok: %ux%u, mode %s\n", g_width, g_height, mode.c_str());
    return g_failures == 0 ? 0 : 1;
}
