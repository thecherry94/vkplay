#include "base/blocks/bc4.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace {

using Values = std::array<uint8_t, 8>;

// What the graphics card makes of the two numbers a block begins with: eight values to
// choose from, seven or five equal steps from one to the other. With five, black and white come
// for nothing. (The number of steps is known to the compiler, for it to divide by multiplying.)
template <int steps>
Values between(int a, int b)
{
    Values v = {static_cast<uint8_t>(a), static_cast<uint8_t>(b)};
    for (int i = 1; i < steps; ++i) v[i + 1] = static_cast<uint8_t>((a * (steps - i) + b * i) / steps);
    if (steps == 5) v[7] = 255;
    return v;
}
Values values_of(int a, int b) { return a > b ? between<7>(a, b) : between<5>(a, b); }

// book-begin: error
// How far 16 texels are from the closest of the values, squared and added up. The loops
// go value by value, not texel by texel, and in plain words: then the compiler sees that
// it can do 16 texels in one step. (With std::min it did not.)
uint32_t error_of(const uint8_t texels[16], const Values& values)
{
    uint8_t off[16];
    for (int i = 0; i < 16; ++i) off[i] = 255;
    for (int k = 0; k < 8; ++k) {
        const uint8_t value = values[k];
        for (int i = 0; i < 16; ++i) {
            const uint8_t texel = texels[i];
            const uint8_t d = static_cast<uint8_t>(texel > value ? texel - value : value - texel);
            off[i] = off[i] < d ? off[i] : d;
        }
    }
    uint32_t sum = 0;
    for (int i = 0; i < 16; ++i) sum += uint32_t{off[i]} * off[i];
    return sum;
}
// book-end: error

}   // namespace

// Tries all pairs of numbers close to the lowest and the highest texel, in both orders: the
// order tells the card which kind of values is meant. Among equals the first one wins.
void bc4_encode(const uint8_t texels[16], uint8_t block[8])
{
    constexpr int kAround = 3;
    const auto [lowest, highest] = std::minmax_element(texels, texels + 16);
    int best[2] = {*lowest, *lowest};
    uint32_t least = *lowest == *highest ? 0 : UINT32_MAX;
    for (const bool seven : {true, false}) {
        for (int k = 0; k < (2 * kAround + 1) * (2 * kAround + 1) && least > 0; ++k) {
            const int low = std::clamp(*lowest + k / (2 * kAround + 1) - kAround, 0, 255), high = std::clamp(*highest + k % (2 * kAround + 1) - kAround, 0, 255);
            if (low == high) continue;
            const int a = seven ? std::max(low, high) : std::min(low, high), b = low + high - a;
            if (const uint32_t error = error_of(texels, values_of(a, b)); error < least) {
                least = error;
                best[0] = a;
                best[1] = b;
            }
        }
    }
    const Values values = values_of(best[0], best[1]);
    uint64_t choices = 0;               // three bits for each texel
    for (int i = 0; i < 16; ++i) {
        const auto closer = [&](uint8_t x, uint8_t y) { return std::abs(x - texels[i]) < std::abs(y - texels[i]); };
        choices |= static_cast<uint64_t>(std::min_element(values.begin(), values.end(), closer) - values.begin()) << (3 * i);
    }
    block[0] = static_cast<uint8_t>(best[0]);
    block[1] = static_cast<uint8_t>(best[1]);
    for (int i = 0; i < 6; ++i) block[2 + i] = static_cast<uint8_t>(choices >> (8 * i));
}
