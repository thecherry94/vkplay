// Test tool: does the light of things that stand still flash?
//   check_flashes <before> <after> <first> <last> <at most> <left> <top> <right> <bottom>
// Two films of the same view, <name>_0012.png and so on (--record). A flash is how much brighter a pixel gets for a moment than it is on average, added up over
// the picture: those of the second film may be at most <at most> times those of the first. And both must show the same light as a whole, within 15 %: who
// takes the lamps out of a mirror also gets rid of its flashes. Only the part between the four edges counts, given in hundredths of the picture.
// The verdict is printed as "film ok" or "film WRONG". Exit codes: 0 ok, 1 wrong or unreadable, 2 bad command line.
#include "base/image_io.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <string>
#include <vector>

namespace {

struct Film {
    double light = 0, flashes = 0;
};

double linear(uint8_t stored)
{
    const double s = stored / 255.0;
    return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
}

bool judge(const std::string& name, int first, int last, const double edges[4], Film& out)
{
    std::vector<double> sum, most;
    for (int frame = first; frame <= last; ++frame) {
        uint32_t width = 0, height = 0;
        std::vector<uint8_t> rgba;
        const std::string file = std::format("{}_{:04}.png", name, frame);
        if (!read_image(file, width, height, rgba) || (frame > first && sum.size() * 4 != rgba.size())) {
            std::printf("cannot use %s\n", file.c_str());
            return false;
        }
        sum.resize(rgba.size() / 4), most.resize(rgba.size() / 4);
        for (size_t i = 0; i < sum.size(); ++i) {
            const double x = 100.0 * static_cast<double>(i % width) / width, y = 100.0 * static_cast<double>(i / width) / height;
            if (x < edges[0] || y < edges[1] || x >= edges[2] || y >= edges[3]) continue;
            const double light = (linear(rgba[4 * i]) + linear(rgba[4 * i + 1]) + linear(rgba[4 * i + 2])) / 3;
            sum[i] += light, most[i] = std::max(most[i], light);
        }
    }
    for (size_t i = 0; i < sum.size(); ++i) {
        const double mean = sum[i] / (last - first + 1);
        out.light += mean, out.flashes += most[i] - mean;
    }
    return true;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 10) {
        std::printf("usage: check_flashes <before> <after> <first> <last> <at most> <left> <top> <right> <bottom>\n");
        return 2;
    }
    const int first = std::atoi(argv[3]), last = std::atoi(argv[4]);
    const double allowed = std::atof(argv[5]);
    const double edges[4] = {std::atof(argv[6]), std::atof(argv[7]), std::atof(argv[8]), std::atof(argv[9])};
    if (last - first < 1 || !(allowed > 0)) return 2;
    Film before, after;
    if (!judge(argv[1], first, last, edges, before) || !judge(argv[2], first, last, edges, after)) return 1;
    const double share = after.flashes / std::max(before.flashes, 1e-9), light = after.light / std::max(before.light, 1e-9);
    const bool ok = share <= allowed && std::abs(light - 1) < 0.15;
    std::printf("flashes %.3f, then %.3f: %.2f times as many, at most %.2f; light %.1f, then %.1f: %.3f times as much\nfilm %s\n", before.flashes, after.flashes, share, allowed, before.light, after.light, light, ok ? "ok" : "WRONG");
    return ok ? 0 : 1;
}
