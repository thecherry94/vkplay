// Test tool: judge pictures of the path tracer (screenshots with
// --set tonemapper=2, i.e. light cut off at 1 and stored as sRGB).
//   check_path same <a.png> <b.png>              two pictures of the same light, apart from noise?
//   check_path raster <path.png> <raster.png> [--allowed <percent>]
//                                                does the path tracer show what the G-buffer renderer shows?
//   check_path noise <few1> <few2> <many1> <many2> <factor>
//                                                `many` have `factor` times the samples: is their noise less by its root?
//   check_path near <a.png> <right.png> <whole> <most> <all>
//                                                is the light of the whole right to <whole> percent, that of 95 in 100
//                                                blocks to <most> and that of every block to <all> percent?
//   check_path surfaces <a.png> <b.png> <percent>    the same surfaces, but for so many pixels at their edges?
//   check_path furnace <a.png> <light>           is everything as bright as the uniform light around it?
//   check_path bias <right.pfm> <other.pfm> <least> <most> <region>
//                                                two pictures in linear light with the same random numbers: does the light
//                                                of the whole differ by <least> to <most> percent, and by at most <region>
//                                                percent in the worst of 4x4 regions?
// The verdict is printed as "pictures ok" or "pictures WRONG".
// Exit codes: 0 ok, 1 wrong or unreadable, 2 bad command line.
#include "base/image_io.h"
#include "base/pfm.h"
#include "base/platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

struct Picture {
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgba;
    int stored(uint32_t x, uint32_t y, int c) const { return rgba[(static_cast<size_t>(y) * width + x) * 4 + static_cast<size_t>(c)]; }
    double light(uint32_t x, uint32_t y, int c) const
    {
        const double s = stored(x, y, c) / 255.0;
        return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    }
};

bool read(const char* file, Picture& out)
{
    return read_image(file, out.width, out.height, out.rgba);
}

bool same_size(const Picture& a, const Picture& b)
{
    if (a.width == b.width && a.height == b.height) return true;
    std::printf("the pictures differ in size\n");
    return false;
}

// Two ways to find what a pixel shows, without any noise. Where an outline passes
// close to the middle of a pixel, they may decide differently.
bool surfaces(const Picture& a, const Picture& b, double allowed)
{
    if (!same_size(a, b)) return false;
    size_t differ = 0;
    for (uint32_t y = 0; y < a.height; ++y) {
        for (uint32_t x = 0; x < a.width; ++x) {
            int most = 0;
            for (int c = 0; c < 3; ++c) most = std::max(most, std::abs(a.stored(x, y, c) - b.stored(x, y, c)));
            differ += most > 3;
        }
    }
    const double percent = 100.0 * static_cast<double>(differ) / (static_cast<double>(a.width) * a.height);
    std::printf("%.2f %% of the pixels differ, %.2f are allowed\n", percent, allowed);
    return percent <= allowed;
}

// book-begin: same
// Blocks of 16x16 pixels, each colour for itself. The differences of a
// block's pixels tell both how large its mean difference is and how large it
// may be by chance: their scatter divided by the root of their number.
constexpr uint32_t kBlock = 16;

bool same(const Picture& a, const Picture& b)
{
    if (!same_size(a, b)) return false;
    uint32_t blocks = 0, off = 0;
    double worst = 0, sum_z = 0, all_a = 0, all_b = 0;
    for (uint32_t by = 0; by + kBlock <= a.height; by += kBlock) {
        for (uint32_t bx = 0; bx + kBlock <= a.width; bx += kBlock) {
            for (int c = 0; c < 3; ++c) {
                double sum = 0, sum2 = 0;
                for (uint32_t y = by; y < by + kBlock; ++y) {
                    for (uint32_t x = bx; x < bx + kBlock; ++x) {
                        const double la = a.light(x, y, c), lb = b.light(x, y, c);
                        all_a += la;
                        all_b += lb;
                        sum += la - lb;
                        sum2 += (la - lb) * (la - lb);
                    }
                }
                const double n = kBlock * kBlock, mean = sum / n;
                // Never surer than the steps of an 8-bit picture allow.
                const double error = std::sqrt(std::max(sum2 / n - mean * mean, 0.0) / n) + 0.0005;
                const double z = mean / error;
                ++blocks;
                off += std::abs(z) > 4;
                worst = std::max(worst, std::abs(z));
                sum_z += z;
            }
        }
    }
    const double overall = sum_z / std::sqrt(static_cast<double>(std::max(blocks, 1u)));
    std::printf("%u blocks, %u off by more than 4 standard errors, worst %.1f; all together %.1f standard errors; light %.5f and %.5f\n",
                blocks, off, worst, overall, all_a / (blocks * kBlock * kBlock), all_b / (blocks * kBlock * kBlock));
    // By chance 1 of 16000 blocks is that far off; a few more because the
    // noise has rare bright dots.
    return blocks > 0 && off * 200 <= blocks && std::abs(overall) < 5;
}
// book-end: same

// book-begin: near
// A picture made another way: it need not be the same, but it must not lose
// its light, its colours or a part of what there is to see.
bool near_enough(const Picture& a, const Picture& right, double whole, double most, double all)
{
    if (!same_size(a, right)) return false;
    std::vector<double> off;                    // percent, for each block and colour
    double sum_a[3] = {}, sum_right[3] = {};
    for (uint32_t by = 0; by + kBlock <= a.height; by += kBlock) {
        for (uint32_t bx = 0; bx + kBlock <= a.width; bx += kBlock) {
            for (int c = 0; c < 3; ++c) {
                double block_a = 0, block_right = 0;
                for (uint32_t y = by; y < by + kBlock; ++y) {
                    for (uint32_t x = bx; x < bx + kBlock; ++x) {
                        block_a += a.light(x, y, c);
                        block_right += right.light(x, y, c);
                    }
                }
                sum_a[c] += block_a;
                sum_right[c] += block_right;
                // Hardly any light, hardly any error: 0.02 is the least a block counts for.
                off.push_back(100 * std::abs(block_a - block_right) / (block_right + 0.02 * kBlock * kBlock));
            }
        }
    }
    if (off.empty()) return false;
    const double pixels = static_cast<double>(off.size() / 3) * kBlock * kBlock;
    double all_off = 0, darkest = 1e9;
    for (int c = 0; c < 3; ++c) {
        darkest = std::min(darkest, sum_right[c] / pixels);
        all_off = std::max(all_off, 100 * std::abs(sum_a[c] / std::max(sum_right[c], 1e-9) - 1));
    }
    std::sort(off.begin(), off.end());
    const double of_95 = off[off.size() * 95 / 100], worst = off.back();
    std::printf("light of the whole off by %.2f %% (allowed %.2f), 95 of 100 blocks by at most %.1f %% (%.1f), the worst by %.1f %% (%.1f); "
                "light to compare with at least %.3f\n", all_off, whole, of_95, most, worst, all, darkest);
    return darkest > 0.02 && all_off <= whole && of_95 <= most && worst <= all;
}
// book-end: near

// book-begin: raster
// The path tracer looks through random points of a pixel, the rasterizer
// through its centre. So a pixel must lie between the darkest and the
// brightest of the rasterizer's 3x3 pixels around it.
bool like_raster(const Picture& path, const Picture& raster, double allowed_percent)
{
    if (!same_size(path, raster)) return false;
    constexpr int kSlack = 4;   // stored steps: the G-buffer rounds colours, roughness and normals
    size_t wrong = 0, lit = 0;
    for (uint32_t y = 1; y + 1 < path.height; ++y) {
        for (uint32_t x = 1; x + 1 < path.width; ++x) {
            bool bad = false;
            for (int c = 0; c < 3; ++c) {
                int lo = 255, hi = 0;
                for (uint32_t k = 0; k < 9; ++k) {
                    const int s = raster.stored(x + k % 3 - 1, y + k / 3 - 1, c);
                    lo = std::min(lo, s);
                    hi = std::max(hi, s);
                }
                const int s = path.stored(x, y, c);
                bad = bad || s < lo - kSlack || s > hi + kSlack;
            }
            if (bad && wrong++ < 5) {
                std::printf("  (%u, %u): path tracer %d %d %d, G-buffer renderer %d %d %d\n", x, y, path.stored(x, y, 0),
                            path.stored(x, y, 1), path.stored(x, y, 2), raster.stored(x, y, 0), raster.stored(x, y, 1), raster.stored(x, y, 2));
            }
            lit += raster.stored(x, y, 0) > 10;
        }
    }
    const double percent = 100.0 * static_cast<double>(wrong) / static_cast<double>(path.rgba.size() / 4);
    std::printf("%zu pixels differ (%.3f %%, allowed %.3f %%), %zu are lit\n", wrong, percent, allowed_percent, lit);
    return percent <= allowed_percent && lit > path.rgba.size() / 4 / 20;
}
// book-end: raster

// book-begin: noise
// How much two pictures of the same thing scatter: the median, so that a few
// bright dots do not decide it. Cut-off pixels are left out.
double scatter(const Picture& a, const Picture& b)
{
    std::vector<double> differences;
    for (uint32_t y = 0; y < a.height; ++y) {
        for (uint32_t x = 0; x < a.width; ++x) {
            double sum = 0;
            bool usable = false;
            for (int c = 0; c < 3; ++c) {
                sum += a.light(x, y, c) - b.light(x, y, c);
                usable = usable || a.stored(x, y, c) != b.stored(x, y, c);
                if (a.stored(x, y, c) == 255 || b.stored(x, y, c) == 255) {
                    usable = false;
                    break;
                }
            }
            if (usable) differences.push_back(std::abs(sum));
        }
    }
    if (differences.size() < a.rgba.size() / 4 / 4) return 0;   // most of the picture must show noise at all
    std::nth_element(differences.begin(), differences.begin() + static_cast<std::ptrdiff_t>(differences.size() / 2), differences.end());
    return differences[differences.size() / 2];
}

bool noise_falls(const Picture (&p)[4], double factor)
{
    if (!same_size(p[0], p[1]) || !same_size(p[0], p[2]) || !same_size(p[0], p[3])) return false;
    const double few = scatter(p[0], p[1]), many = scatter(p[2], p[3]), want = std::sqrt(factor);
    if (!(few > 0 && many > 0)) {
        std::printf("too little noise to judge\n");
        return false;
    }
    std::printf("noise %.5f with few samples, %.5f with %.0f times as many: ratio %.2f, expected %.2f\n", few, many, factor, few / many, want);
    return std::abs(few / many / want - 1) < 0.15;
}
// book-end: noise

// book-begin: furnace
// White metal in uniform light sends back all it gets, so everything must
// vanish against the surroundings. Nothing may return more than it receives.
// Less, in few places: the model of rough surfaces misses up to 0.011 per
// bounce (pbr.slang), a normal map turns light into the surface it is painted
// on, and where a sphere stands on the ground light is still under way
// when the bounces are used up.
bool furnace(const Picture& a, double light)
{
    double lowest = 1e9, highest = 0;
    uint32_t blocks = 0, darker = 0;
    for (uint32_t by = 0; by + kBlock <= a.height; by += kBlock) {
        for (uint32_t bx = 0; bx + kBlock <= a.width; bx += kBlock) {
            double sum = 0;
            for (uint32_t y = by; y < by + kBlock; ++y) {
                for (uint32_t x = bx; x < bx + kBlock; ++x) sum += a.light(x, y, 1);
            }
            const double share = sum / (kBlock * kBlock) / light;
            lowest = std::min(lowest, share);
            highest = std::max(highest, share);
            ++blocks;
            darker += share < 0.97;
        }
    }
    std::printf("%u blocks return %.3f to %.3f of the light, %u less than 0.97\n", blocks, lowest, highest, darker);
    return darker * 8 <= blocks && lowest > 0.88 && highest < 1.015;
}
// book-end: furnace

// book-begin: bias
// Some faster ways are allowed to be a little wrong. How wrong, chance would
// hide; but where both pictures follow the same paths, it is the same chance in
// both, and what is left is the bias. The largest of the three colours counts.
// It must also not be too small: then the picture does not show what it is for.
bool biased(const FloatImage& right, const FloatImage& other, double least, double most, double most_in_region)
{
    if (right.width != other.width || right.height != other.height || right.width < 4 || right.height < 4) {
        std::printf("the pictures differ in size, or are too small\n");
        return false;
    }
    constexpr uint32_t kGrid = 4;
    double sums[kGrid * kGrid][3][2] = {}, whole[3][2] = {};
    for (uint32_t y = 0; y < right.height; ++y) {
        for (uint32_t x = 0; x < right.width; ++x) {
            const size_t at = (size_t{y} * right.width + x) * 3;
            const uint32_t region = y * kGrid / right.height * kGrid + x * kGrid / right.width;
            for (size_t c = 0; c < 3; ++c) {
                const double both[2] = {right.rgb[at + c], other.rgb[at + c]};
                for (int k = 0; k < 2; ++k) {
                    sums[region][c][k] += both[k];
                    whole[c][k] += both[k];
                }
            }
        }
    }
    const auto off = [](const double (&s)[3][2]) {
        double worst = 0;
        for (int c = 0; c < 3; ++c) {
            const double percent = 100.0 * (s[c][1] - s[c][0]) / std::max(s[c][0], 1e-9);
            if (!(std::abs(percent) <= std::abs(worst))) worst = percent;     // not a number counts as worst
        }
        return worst;
    };
    double worst = 0;
    for (const auto& region : sums) {
        const double percent = off(region);
        if (!(std::abs(percent) <= std::abs(worst))) worst = percent;
    }
    const double all = off(whole);
    std::printf("light of the whole %+.2f %% (from %.2f to %.2f %% allowed), of the worst region %+.2f %% (%.2f %%)\n", all, least, most,
                worst, most_in_region);
    return std::abs(all) >= least && std::abs(all) <= most && std::abs(worst) <= most_in_region;
}
// book-end: bias

int usage()
{
    std::printf("usage: check_path same <a> <b> | near <a> <right> <whole> <most> <all> |\n"
                "       raster <path> <raster> [--allowed <percent>] |\n"
                "       noise <few1> <few2> <many1> <many2> <factor> | furnace <a> <light> |\n"
                "       bias <right.pfm> <other.pfm> <least> <most> <region>\n");
    return 2;
}

}   // namespace

int main(int argc, char** argv)
{
    const std::string mode = argc > 1 ? argv[1] : "";
    Picture p[4];
    bool ok = false;
    if (mode == "same" && argc == 4) {
        if (!read(argv[2], p[0]) || !read(argv[3], p[1])) return 1;
        ok = same(p[0], p[1]);
    } else if (mode == "near" && argc == 7) {
        if (!read(argv[2], p[0]) || !read(argv[3], p[1])) return 1;
        ok = near_enough(p[0], p[1], std::atof(argv[4]), std::atof(argv[5]), std::atof(argv[6]));
    } else if (mode == "raster" && (argc == 4 || (argc == 6 && std::string(argv[4]) == "--allowed"))) {
        if (!read(argv[2], p[0]) || !read(argv[3], p[1])) return 1;
        ok = like_raster(p[0], p[1], argc == 6 ? std::atof(argv[5]) : 0.0);
    } else if (mode == "surfaces" && argc == 5) {
        if (!read(argv[2], p[0]) || !read(argv[3], p[1])) return 1;
        ok = surfaces(p[0], p[1], std::atof(argv[4]));
    } else if (mode == "noise" && argc == 7) {
        for (int i = 0; i < 4; ++i) {
            if (!read(argv[2 + i], p[i])) return 1;
        }
        ok = noise_falls(p, std::atof(argv[6]));
    } else if (mode == "furnace" && argc == 4 && std::atof(argv[3]) > 0) {
        if (!read(argv[2], p[0])) return 1;
        ok = furnace(p[0], std::atof(argv[3]));
    } else if (mode == "bias" && argc == 7) {
        FloatImage right, other;
        if (!read_pfm(path_from_text(argv[2]), right) || !read_pfm(path_from_text(argv[3]), other)) return 1;
        ok = biased(right, other, std::atof(argv[4]), std::atof(argv[5]), std::atof(argv[6]));
    } else {
        return usage();
    }
    std::printf("pictures %s\n", ok ? "ok" : "WRONG");
    return ok ? 0 : 1;
}
