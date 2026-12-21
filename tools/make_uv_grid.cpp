// Writes the UV test texture, assets/textures/uv_grid.png: 8 x 8 cells with
// white lines between them. Green grows with u (to the right), blue with v
// (downwards), so a mirrored or rotated mapping is visible at a glance. No
// cell is reddish, so the texture cannot be mistaken for a red object.
//   make_uv_grid <out.png>
// The PNG is committed; run this only to regenerate it.
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <cstdint>
#include <cstdio>
#include <vector>

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: make_uv_grid <out.png>\n");
        return 2;
    }
    const int size = 512, cell = 64, half_line = 2;   // lines are 4 pixels wide, centred on cell borders
    std::vector<uint8_t> pixels(static_cast<size_t>(size) * size * 4);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const int cx = x % cell, cy = y % cell;
            const bool line = cx < half_line || cx >= cell - half_line || cy < half_line || cy >= cell - half_line;
            uint8_t* p = &pixels[(static_cast<size_t>(y) * size + x) * 4];
            p[0] = line ? 255 : 40;
            p[1] = line ? 255 : static_cast<uint8_t>(80 + 20 * (x / cell));
            p[2] = line ? 255 : static_cast<uint8_t>(120 + 15 * (y / cell));
            p[3] = 255;
        }
    }
    if (!stbi_write_png(argv[1], size, size, 4, pixels.data(), size * 4)) {
        std::printf("cannot write %s\n", argv[1]);
        return 1;
    }
    return 0;
}
