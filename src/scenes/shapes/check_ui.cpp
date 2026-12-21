// Test tool: the UI panel is drawn where it should be and nowhere else.
//   check_ui <plain.png> <with_ui.png> <x> <y> <width> <height>
// Both screenshots show the same frame, one without and one with the UI
// (--ui). They must be identical outside the panel's rectangle and differ
// in a good part of the pixels inside it.
#include "base/image_io.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

int main(int argc, char** argv)
{
    if (argc != 7) {
        std::printf("usage: check_ui <plain.png> <with_ui.png> <x> <y> <width> <height>\n");
        return 2;
    }
    const uint32_t rx = static_cast<uint32_t>(std::atoi(argv[3])), ry = static_cast<uint32_t>(std::atoi(argv[4]));
    const uint32_t rw = static_cast<uint32_t>(std::atoi(argv[5])), rh = static_cast<uint32_t>(std::atoi(argv[6]));

    uint32_t w = 0, h = 0, w2 = 0, h2 = 0;
    std::vector<uint8_t> plain, with_ui;
    if (!read_image(argv[1], w, h, plain) || !read_image(argv[2], w2, h2, with_ui)) return 1;
    if (w != w2 || h != h2) {
        std::printf("FAIL sizes differ: %ux%u and %ux%u\n", w, h, w2, h2);
        return 1;
    }

    uint32_t inside_changed = 0, outside_changed = 0;
    for (uint32_t y = 0; y < h; ++y) {
        for (uint32_t x = 0; x < w; ++x) {
            const size_t i = (static_cast<size_t>(y) * w + x) * 4;
            const bool changed =
                plain[i] != with_ui[i] || plain[i + 1] != with_ui[i + 1] || plain[i + 2] != with_ui[i + 2];
            if (!changed) continue;
            const bool inside = x >= rx && x < rx + rw && y >= ry && y < ry + rh;
            ++(inside ? inside_changed : outside_changed);
        }
    }
    const uint32_t inside_total = rw * rh;
    std::printf("pixels changed by the UI: %u of %u inside the panel, %u outside\n", inside_changed, inside_total,
                outside_changed);

    int failures = 0;
    if (outside_changed != 0) {
        std::printf("FAIL the UI changed pixels outside its panel\n");
        ++failures;
    }
    if (inside_changed * 20 < inside_total) {   // less than 5 %
        std::printf("FAIL the panel is not visible\n");
        ++failures;
    }
    // The panel has Dear ImGui's own colours. Its title bar is (41, 74, 122)
    // in the dark style; drawn through an sRGB view it would be encoded a
    // second time and come out pale, around (112, 147, 184).
    {
        const uint32_t x = rx + rw - 40, y = ry + 8;   // right part of the title bar, clear of the title text
        const size_t i = (static_cast<size_t>(y) * w + x) * 4;
        const int r = with_ui[i], g = with_ui[i + 1], b = with_ui[i + 2];
        std::printf("title bar at (%u, %u): (%d, %d, %d)\n", x, y, r, g, b);
        if (std::abs(r - 41) > 3 || std::abs(g - 74) > 3 || std::abs(b - 122) > 3) {
            std::printf("FAIL the title bar is not (41, 74, 122): the UI's colours are wrong\n");
            ++failures;
        }
    }
    if (failures == 0) std::printf("ui ok\n");
    return failures == 0 ? 0 : 1;
}
