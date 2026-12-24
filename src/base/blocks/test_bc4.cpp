// Our encoder for one number per texel against the library's: the same blocks to the
// byte, and several times as fast.
#include "base/blocks/bc4.h"

#include <rgbcx.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

int main()
{
    rgbcx::init();
    // Blocks as pictures have them and as they do not: slopes with noise, few different values, extremes.
    std::mt19937 random(5);
    const auto any = [&](int most) { return static_cast<int>(random() % static_cast<uint32_t>(most + 1)); };
    std::vector<uint8_t> texels;
    constexpr int kBlocks = 60000;
    for (int block = 0; block < kBlocks; ++block) {
        const int kind = block % 6, base = any(255), across = any(40) - 20, down = any(40) - 20, noise = any(block % 12 == 0 ? 0 : 30), other = any(255);
        for (int i = 0; i < 16; ++i) {
            const int smooth = base + (across * (i % 4) + down * (i / 4)) / 4 + (noise > 0 ? any(noise) : 0);
            const int value = kind < 3 ? smooth : kind == 3 ? any(255) : kind == 4 ? (any(1) != 0 ? base : other) : (any(3) == 0 ? 255 * any(1) : smooth);
            texels.push_back(static_cast<uint8_t>(std::clamp(value, 0, 255)));
        }
    }
    std::vector<uint8_t> ours(kBlocks * 8), theirs(kBlocks * 8);
    const auto ms = [](const auto& work) {
        const auto start = std::chrono::steady_clock::now();
        work();
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    };
    const double our_ms = ms([&] {
        for (size_t i = 0; i < kBlocks; ++i) bc4_encode(&texels[i * 16], &ours[i * 8]);
    });
    const double their_ms = ms([&] {
        for (size_t i = 0; i < kBlocks; ++i) rgbcx::encode_bc4_hq(&theirs[i * 8], &texels[i * 16], 1);
    });
    int different = 0;
    for (size_t i = 0; i < kBlocks; ++i) different += std::memcmp(&ours[i * 8], &theirs[i * 8], 8) != 0;
    std::printf("%d of %d blocks differ; %.2f and %.2f microseconds a block, %.1f times as fast\n", different, kBlocks, 1000 * our_ms / kBlocks, 1000 * their_ms / kBlocks,
                their_ms / our_ms);
    return different == 0 && our_ms * 2 < their_ms ? 0 : 1;
}
