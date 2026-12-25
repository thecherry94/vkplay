// Test tool: check a screenshot of assets/models/test_scene.gltf.
//   check_model <file.png> <x,y,z,yaw,pitch> <mode> [other.png]
// Modes: lit, back, roughness, metallic, color, normals, geometric,
// geometric_back, edges; exposure compares with a second picture taken two stops brighter.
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

bool is(Color c, float r, float g, float b, float tolerance)
{
    return std::abs(c.r - r) <= tolerance && std::abs(c.g - g) <= tolerance && std::abs(c.b - b) <= tolerance;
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

// From behind: sheets with one side are not there, the one with two sides
// is, and with the sun on this side its back is sunlit.
void check_back()
{
    const Color sheet = at("two-sided sheet, solid cell", {-0.375f, 2.375f, 0});
    expect(sheet.b > sheet.r * 1.3f, "a two-sided sheet is visible from behind");
    expect(sheet.b > 200, "its back is lit by a sun on this side");
    const Color gone = at("one-sided panel", {-1.8f, 2.25f, 0}), sky = at("sky beside it", {-1.8f, 2.7f, 0});
    expect(std::abs(gone.lum() - sky.lum()) < 25 && gone.b > gone.r, "a one-sided panel is not visible from behind");
}

double linear(float stored)
{
    const double s = stored / 255.0;
    return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
}

void check_lit(const CameraPose& pose)
{
    // The sun: the default in model_settings.h.
    const glm::vec3 to_sun = glm::normalize(glm::vec3(0.6f, 0.6f, 0.55f));
    // Where a sphere mirrors the sun into the camera.
    const auto highlight = [&](glm::vec3 centre) {
        return centre + 0.5f * glm::normalize(to_sun + glm::normalize(pose.position - centre));
    };
    const auto front = [&](glm::vec3 centre) { return centre + 0.5f * glm::normalize(pose.position - centre); };

    const Color gold = at("smooth gold, front", front(kSmoothGold));
    expect(gold.r > gold.b * 1.3f, "gold reflects its own colour");
    // Recorded values, taken after the picture was looked at. They hold the
    // light from the surroundings in place: smooth gold shows only its
    // mirrored part, the panel leaning down almost only its scattered part.
    expect(is(gold, 188, 179, 134, 8), "smooth gold mirrors the horizon");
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

    expect(is(down, 96, 94, 91, 6), "light from below is dim and brownish");
    expect(is(left, 132, 136, 142, 6), "light from the side is bluish");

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

    const auto top = [](float x, float dx, float dy) { return glm::vec3(x + dx, 3.3f + dy, 0.0f); };
    const Color shut = at("occluded half", top(-3.0f, -0.25f, 0)), open = at("open half", top(-3.0f, 0.25f, 0));
    expect(open.lum() > shut.lum() + 15 && open.b > shut.b + 20, "occlusion takes away the sky's light only");
    const Color glow = at("glowing quarter", top(-1.8f, -0.375f, 0)), dark = at("dark part", top(-1.8f, 0.125f, 0));
    expect(glow.r > 200 && dark.r < 90, "emission follows its texture, which stops at its edge");
    const Color flat_a = at("strength 0, left", top(-0.6f, -0.25f, 0.25f)), flat_b = at("strength 0, right", top(-0.6f, 0.25f, 0.25f));
    expect(std::abs(flat_a.lum() - flat_b.lum()) < 4, "a normal map of strength 0 does nothing");
    const Color t_up = at("mirrored tangent, up is down", top(0.6f, -0.25f, -0.25f)), t_down = at("mirrored tangent, down is up", top(0.6f, 0.25f, -0.25f));
    expect(t_down.lum() > t_up.lum() + 25, "the tangent's sign turns green around");
    const Color flattened = at("flattened square", {3.0f, 2.0f, 0});
    expect(std::abs(flattened.lum() - flat_a.lum()) < 8, "a flattened object is lit like one that is not");

    const Color ground = at("ground", {0, 0, 2.5f});
    expect(ground.lum() > 60 && ground.lum() < 220, "the ground is lit and not burnt out");
}

}   // namespace

int main(int argc, char** argv)
{
    CameraPose pose;
    if (argc < 4 || argc > 6 || !parse_camera_pose(argv[2], pose)) {
        std::printf("usage: check_model <file.png> <x,y,z,yaw,pitch> <lit|roughness|metallic>\n");
        return 2;
    }
    if (!read_image(argv[1], g_width, g_height, g_pixels)) return 1;
    g_view_proj = camera_projection(pose.fov_y, static_cast<float>(g_width) / static_cast<float>(g_height)) * camera_view(pose);

    const std::string mode = argv[3];
    if (mode == "lit") {
        check_lit(pose);
    } else if (mode == "back") {
        check_back();
    } else if (mode == "color") {
        // The stored colours come back unchanged: decoded on reading, encoded
        // on writing. The texture runs across twice; stopped at its edge
        // instead, the third quarter would show the second colour.
        for (int i = 0; i < 4; ++i) {
            const Color c = at("two colours", {3.0f - 0.375f + 0.25f * static_cast<float>(i), 3.3f, 0});
            expect(i % 2 == 0 ? is(c, 128, 64, 32, 3) : is(c, 32, 64, 128, 3), "the texture's colours, repeated");
        }
    } else if (mode == "normals") {
        // On the squashed sphere at x = 0.25 of its radius 0.5: the normal
        // before is (0.5, 0, 0.866); squashing z to a quarter makes it
        // (0.143, 0, 0.990), shown as 0.571 and stored as 199. Transformed
        // like a position it would be (0.918, 0, 0.397), stored as 250.
        const Color c = at("squashed sphere", {1.8f + 0.25f, 3.3f, 0.433f * 0.25f});
        expect(std::abs(c.r - 199) <= 6, "normals survive uneven scaling");
    } else if (mode == "geometric") {
        // A direction towards the camera, (0, 0, 1), is shown as 0.5, 0.5, 1
        // and stored as 188, 188, 255. The triangles' own normals know
        // nothing of normal maps, mirroring or flattening.
        for (float x : {-1.8f, 1.8f}) {
            for (float dx : {-0.25f, 0.25f}) {
                expect(is(at("quarter of a normal map", {x + dx, 2.25f, 0}), 188, 188, 255, 2), "a flat panel faces the camera");
            }
        }
        expect(is(at("two-sided sheet", {-0.375f, 2.375f, 0}), 188, 188, 255, 2), "so does the sheet with holes");
        expect(is(at("flattened square", {3.0f, 2.0f, 0}), 188, 188, 255, 2), "so does the flattened square");
        expect(is(at("ground", {0, 0, 2.5f}), 188, 255, 188, 2), "the ground's normal points up");
        // The squashed sphere of mode "normals": one facet is a few degrees
        // off the smooth normal, 199 there.
        const Color sphere = at("squashed sphere", {1.8f + 0.25f, 3.3f, 0.433f * 0.25f});
        expect(std::abs(sphere.r - 199) <= 9 && sphere.b > 250, "a curved surface's facets lean with it");
    } else if (mode == "geometric_back") {
        expect(is(at("two-sided sheet", {-0.375f, 2.375f, 0}), 188, 188, 0, 2), "the back's normal points to this side");
    } else if (mode == "edges") {
        // Sky, ground and horizon are all brighter than this; pixels the
        // lighting pass left out hold no emission and stay black.
        uint32_t dark = 0;
        const auto look = [&](uint32_t x, uint32_t y) {
            const uint8_t* p = &g_pixels[(static_cast<size_t>(y) * g_width + x) * 4];
            if (p[0] + p[1] + p[2] < 200) ++dark;
        };
        for (uint32_t y = 0; y < g_height; ++y) look(g_width - 1, y);
        for (uint32_t x = 0; x < g_width; ++x) look(x, g_height - 1);
        std::printf("  %u dark pixels in the last column and row\n", dark);
        expect(g_width % 8 != 0 && g_height % 8 != 0 && dark == 0, "the picture is lit to its edges");
    } else if (mode == "rays") {
        // View 8: white where a ray finds what the rasterizer drew, grey
        // where both see sky, black where they disagree. At outlines a pixel
        // may fall on either side, so single black pixels are allowed there;
        // a black 3x3 block is not an outline.
        const auto black = [](uint32_t x, uint32_t y) { return g_pixels[(static_cast<size_t>(y) * g_width + x) * 4] < 64; };
        size_t agree = 0, differ = 0, blocks = 0;
        for (uint32_t y = 1; y + 1 < g_height; ++y) {
            for (uint32_t x = 1; x + 1 < g_width; ++x) {
                const uint8_t value = g_pixels[(static_cast<size_t>(y) * g_width + x) * 4];
                agree += value > 192;
                differ += value < 64;
                bool all = true;
                for (uint32_t k = 0; k < 9; ++k) all = all && black(x + k % 3 - 1, y + k / 3 - 1);
                if (all && blocks++ < 5) std::printf("  rays and rasterizer disagree around (%u, %u)\n", x, y);
            }
        }
        std::printf("  %zu pixels agree, %zu differ, %zu blocks of 3x3 differ\n", agree, differ, blocks);
        expect(agree > g_width * g_height / 20, "something is in view");
        expect(blocks == 0, "no area where rays and rasterizer disagree");
        expect(differ * 200 < agree, "fewer than 0.5 % differ, all at outlines");
    } else if (mode == "shade") {
        // The lit picture must use the shadows and nothing but the shadows:
        // where the visibility view (already proven) is black, it equals
        // the picture without a sun; where it is white, it is brighter.
        std::vector<uint8_t> dark, visible;
        const std::vector<uint8_t> lit = g_pixels;
        if (argc != 6 || !read_image(argv[4], g_width, g_height, dark) || !read_image(argv[5], g_width, g_height, visible)) return 1;
        size_t shadow = 0, sunny = 0, wrong_shadow = 0, not_brighter = 0;
        for (size_t i = 0; i + 3 < lit.size(); i += 4) {
            const int lum = lit[i] + lit[i + 1] + lit[i + 2], base = dark[i] + dark[i + 1] + dark[i + 2];
            if (visible[i] == 0) {
                ++shadow;
                wrong_shadow += std::abs(lum - base) > 3;
            } else if (visible[i] == 255) {
                ++sunny;
                not_brighter += lum <= base + 3;
            }
        }
        std::printf("  %zu pixels in shadow, %zu of them not as without the sun; %zu in the sun, %zu not brighter\n", shadow,
                    wrong_shadow, sunny, not_brighter);
        expect(shadow > 10000 && sunny > 10000, "both sun and shadow are in view");
        expect(wrong_shadow == 0, "in shadow only the sky's light is left");
        expect(not_brighter * 1000 < sunny, "the sun makes everything it reaches brighter");
    } else if (mode == "exposure") {
        const Color dim = at("ground, two stops down", {0, 0, 2.5f});
        if (argc != 5 || !read_image(argv[4], g_width, g_height, g_pixels)) return 1;
        const Color bright = at("ground", {0, 0, 2.5f});
        const double ratio = linear(bright.g) / linear(dim.g);
        std::printf("  ratio %.3f\n", ratio);
        expect(ratio > 3.8 && ratio < 4.2, "two stops are a factor of four");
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
