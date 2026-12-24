// Test tool: how far is one picture's light from another's?
//   compare_light <picture.pfm> <right.pfm> [--exposure E] [--at-most ERROR] [--mean-within SHARE] [--better-than <other.pfm> FACTOR]
// Error: root mean square of stored 8-bit values after exposure, as a viewer
// sees it (base/tests/picture_error.h). --mean-within: the mean light may be
// off by this share. --better-than: the error must be smaller than FACTOR
// times that of the other picture. Light below 0 is always wrong: nobody has written that pixel (show_unwritten in realtime_paths.h).
#include "base/pfm.h"
#include "base/tests/picture_error.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

bool read(const char* file, double exposure, Picture& out, double& mean)
{
    FloatImage image;
    if (!read_pfm(file, image)) return false;
    out = {image.width, image.height, {}};
    mean = 0;
    for (size_t i = 0; i < image.rgb.size(); i += 3) {
        const glm::dvec3 c = {image.rgb[i], image.rgb[i + 1], image.rgb[i + 2]};
        mean += c.r + c.g + c.b;
        out.pixels.push_back(c * std::exp2(exposure));
    }
    return std::isfinite(mean);
}

}   // namespace

int main(int argc, char** argv)
{
    double exposure = 0, at_most = 0, mean_within = 0, factor = 0;
    std::string other_file;
    bool usage = argc < 3;
    for (int i = 3; i < argc; ++i) {
        const std::string option = argv[i];
        const int values = option == "--better-than" ? 2 : 1;
        if (i + values >= argc) usage = true;
        else if (option == "--exposure") exposure = std::atof(argv[i + 1]);
        else if (option == "--at-most") at_most = std::atof(argv[i + 1]);
        else if (option == "--mean-within") mean_within = std::atof(argv[i + 1]);
        else if (option == "--better-than") {
            other_file = argv[i + 1];
            factor = std::atof(argv[i + 2]);
        } else usage = true;
        i += values;
    }
    if (usage) {
        std::printf("usage: compare_light <picture.pfm> <right.pfm> [--exposure E] [--at-most ERROR] [--mean-within SHARE] [--better-than <other.pfm> FACTOR]\n");
        return 2;
    }
    Picture picture, right, other;
    double mean = 0, right_mean = 0, other_mean = 0;
    if (!read(argv[1], exposure, picture, mean) || !read(argv[2], exposure, right, right_mean) ||
        (!other_file.empty() && !read(other_file.c_str(), exposure, other, other_mean)) || picture.width != right.width ||
        picture.height != right.height || (!other_file.empty() && (other.width != right.width || other.height != right.height))) {
        std::printf("the pictures cannot be compared\n");
        return 2;
    }
    const PictureError error = picture_error(picture, right, 16);
    const double off = mean / right_mean - 1;
    std::printf("error %.3f, worst tile %.3f, mean light off by %+.2f %%\n", error.rms, error.worst_tile, off * 100);
    size_t unwritten = 0;
    for (const glm::dvec3& c : picture.pixels) unwritten += std::min({c.r, c.g, c.b}) < -0.001;
    if (unwritten > 0) std::printf("%zu pixels with light below 0\n", unwritten);
    bool ok = unwritten == 0 && (at_most == 0 || error.rms <= at_most) && (mean_within == 0 || std::abs(off) <= mean_within);
    if (!other_file.empty()) {
        const double other_error = picture_error(other, right, 16).rms;
        std::printf("the other picture's error: %.3f\n", other_error);
        ok = ok && error.rms < factor * other_error;
    }
    std::printf("light %s\n", ok ? "ok" : "WRONG");
    return ok ? 0 : 1;
}
