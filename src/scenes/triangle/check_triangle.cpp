// Test tool: check that a screenshot has the expected size and shows the
// step-0 triangle (red top, green bottom-right, blue bottom-left) on the
// dark background.
//   check_triangle <file.png> <width> <height>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include <stb_image.h>

#include <cstdio>
#include <cstdlib>

struct Pixel {
    int r, g, b;
};

static const Pixel kBackground = {39, 39, 48};   // linear (0.02, 0.02, 0.03) sRGB-encoded

static int g_failures = 0;

static void fail(const char* what, int x, int y, Pixel p)
{
    std::printf("FAIL %s at (%d, %d): got (%d, %d, %d)\n", what, x, y, p.r, p.g, p.b);
    ++g_failures;
}

int main(int argc, char** argv)
{
    if (argc != 4) {
        std::printf("usage: check_triangle <file.png> <width> <height>\n");
        return 2;
    }
    const int want_w = std::atoi(argv[2]);
    const int want_h = std::atoi(argv[3]);

    int w = 0, h = 0, channels = 0;
    unsigned char* data = stbi_load(argv[1], &w, &h, &channels, 4);
    if (!data) {
        std::printf("FAIL cannot load %s: %s\n", argv[1], stbi_failure_reason());
        return 1;
    }
    if (w != want_w || h != want_h) {
        std::printf("FAIL size is %dx%d, expected %dx%d\n", w, h, want_w, want_h);
        return 1;
    }

    auto at = [&](int x, int y) {
        const unsigned char* p = data + (static_cast<size_t>(y) * w + x) * 4;
        return Pixel{p[0], p[1], p[2]};
    };
    auto near_background = [](Pixel p) {
        return std::abs(p.r - kBackground.r) <= 3 && std::abs(p.g - kBackground.g) <= 3 &&
               std::abs(p.b - kBackground.b) <= 3;
    };

    const int corners[4][2] = {{0, 0}, {w - 1, 0}, {0, h - 1}, {w - 1, h - 1}};
    for (const auto& c : corners) {
        if (!near_background(at(c[0], c[1]))) fail("corner is not background", c[0], c[1], at(c[0], c[1]));
    }

    {
        const int x = w / 2, y = h / 2;
        const Pixel p = at(x, y);
        const bool differs = std::abs(p.r - kBackground.r) > 30 || std::abs(p.g - kBackground.g) > 30 ||
                             std::abs(p.b - kBackground.b) > 30;
        if (!differs) fail("centre is background, no triangle", x, y, p);
    }
    {
        const int x = w / 2, y = static_cast<int>(h * 0.3);
        const Pixel p = at(x, y);
        if (!(p.r > p.g && p.r > p.b)) fail("top is not red-dominant", x, y, p);
    }
    {
        const int x = static_cast<int>(w * 0.7), y = static_cast<int>(h * 0.725);
        const Pixel p = at(x, y);
        if (!(p.g > p.r && p.g > p.b)) fail("bottom-right is not green-dominant", x, y, p);
    }
    {
        const int x = static_cast<int>(w * 0.3), y = static_cast<int>(h * 0.725);
        const Pixel p = at(x, y);
        if (!(p.b > p.r && p.b > p.g)) fail("bottom-left is not blue-dominant", x, y, p);
    }

    stbi_image_free(data);
    if (g_failures == 0) std::printf("image ok: %dx%d, triangle present\n", w, h);
    return g_failures == 0 ? 0 : 1;
}
