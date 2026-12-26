#include "base/texture_image.h"
#include "base/texture_stream_steps.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <random>

static int g_failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %d %s\n", __LINE__, #c); ++g_failures; } } while (0)

int main()
{
    std::mt19937 random(9);
    for (int round = 0; round < 300; ++round) {
        const TextureFormat format = std::array{TextureFormat::Bc7, TextureFormat::Bc5, TextureFormat::Bc4, TextureFormat::Rgba8}[random() % 4];
        const uint32_t w = 1 + random() % 1500, h = 1 + random() % 1500;
        TextureExchange e;
        e.data = texture_image_layout(format, false, w, h);
        for (uint8_t& b : e.data.bytes) b = static_cast<uint8_t>(random());
        std::vector<uint8_t> arrived(e.data.bytes.size(), 0), seen(e.data.bytes.size(), 0);
        const size_t space = 70000 + random() % 400000;      // a row of the widest is 24 KB; staging of a frame
        int frames = 0, last_level = 1000;
        for (bool done = false; !done && frames < 10000; ++frames) {
            size_t used = random() % 3 == 0 ? random() % 30000 : 0;       // somebody else has been there before
            const size_t before = used;
            std::vector<TextureCopy> copies;
            std::vector<uint8_t> staging(space);
            done = texture_exchange_step(e, space, used, copies);
            CHECK(used <= space && used >= before && (done || !copies.empty()));
            size_t end = before;
            for (const TextureCopy& c : copies) {
                const TextureLevel& level = e.data.levels.at(c.level);
                const BlockSize block = block_size(format);
                CHECK(c.to >= end && c.to % 16 == 0 && c.to + c.size <= space && c.from >= level.offset && c.from + c.size <= level.offset + level.size);
                CHECK(c.width == level.width && c.y % block.edge == 0 && c.y + c.height <= level.height && static_cast<int>(c.level) <= last_level);
                // As many bytes as so many rows of blocks have, and from the right place.
                const size_t row = size_t{(level.width + block.edge - 1) / block.edge} * block.bytes;
                CHECK(c.size == row * ((c.height + block.edge - 1) / block.edge) && c.from == level.offset + row * (c.y / block.edge));
                std::memcpy(&staging[c.to], &e.data.bytes[c.from], c.size);
                std::memcpy(&arrived[c.from], &staging[c.to], c.size);
                for (size_t i = 0; i < c.size; ++i) ++seen[c.from + i];
                end = c.to + c.size, last_level = static_cast<int>(c.level);
            }
        }
        CHECK(arrived == e.data.bytes);
        size_t twice = 0;
        for (const TextureLevel& l : e.data.levels) for (size_t i = 0; i < l.size; ++i) twice += seen[l.offset + i] != 1;
        CHECK(twice == 0);
    }
    std::printf(g_failures ? "exchanges are WRONG\n" : "every byte goes once, to its place, the coarse ones first\n");
    return g_failures ? 1 : 0;
}
