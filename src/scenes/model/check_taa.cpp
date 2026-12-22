// Test tool: is an anti-aliased picture close to one with many samples per
// pixel?
//   check_taa <picture.png> <large.png> <plain.png> <share> <loss>
// large.png shows the same view several times as large, without
// anti-aliasing: averaged with the renderer's own filter it is the
// reference. plain.png is the view without anti-aliasing at the picture's
// size. The error may be at most `share` of plain.png's, and no tile may be
// worse than there by more than `loss` steps of 255.
//   check_taa --self-test <motion_scene.gltf>
// judges pictures made up here, right ones and wrong ones, and loads the scene.
#include "base/image_io.h"
#include "base/model_data.h"
#include "base/tests/picture_error.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

constexpr uint32_t kTile = 32;

double linear(uint8_t stored_value)
{
    const double s = stored_value / 255.0;
    return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
}

bool load(const char* file, Picture& out)
{
    std::vector<uint8_t> rgba;
    if (!read_image(file, out.width, out.height, rgba)) return false;
    out.pixels.clear();
    for (size_t i = 0; i + 3 < rgba.size(); i += 4) out.pixels.push_back({linear(rgba[i]), linear(rgba[i + 1]), linear(rgba[i + 2])});
    return true;
}

// The large picture's pixels as samples, over 3 x 3 of the small one's.
Picture shrink(const Picture& large, uint32_t factor)
{
    Picture out = {large.width / factor, large.height / factor, {}};
    const int f = static_cast<int>(factor), w = static_cast<int>(large.width), h = static_cast<int>(large.height);
    for (int y = 0; y < static_cast<int>(out.height); ++y) {
        for (int x = 0; x < static_cast<int>(out.width); ++x) {
            glm::dvec3 sum(0);
            double weight = 0;
            for (int j = std::max((y - 1) * f, 0); j < std::min((y + 2) * f, h); ++j) {
                for (int i = std::max((x - 1) * f, 0); i < std::min((x + 2) * f, w); ++i) {
                    const double g = sample_weight((i + 0.5) / f - x - 0.5, (j + 0.5) / f - y - 0.5);
                    sum += g * to_average(large.at(static_cast<uint32_t>(i), static_cast<uint32_t>(j)));
                    weight += g;
                }
            }
            out.pixels.push_back(from_average(sum / weight));
        }
    }
    return out;
}

bool judge(const Picture& picture, const Picture& large, const Picture& plain, double share, double loss)
{
    const uint32_t factor = large.width / std::max(picture.width, 1u);
    if (factor < 2 || large.width != picture.width * factor || large.height != picture.height * factor ||
        plain.width != picture.width || plain.height != picture.height) {
        std::printf("the sizes of the pictures do not fit together\n");
        return false;
    }
    const Picture wanted = shrink(large, factor);
    const PictureError e = picture_error(picture, wanted, kTile), without = picture_error(plain, wanted, kTile);
    const double worst = worst_loss(e, without);
    const bool ok = without.rms > 1 && e.rms < share * without.rms && worst < loss;
    size_t where = 0;
    for (size_t t = 0; t < e.tiles.size(); ++t) {
        if (e.tiles[t] - without.tiles[t] > e.tiles[where] - without.tiles[where]) where = t;
    }
    const size_t columns = (picture.width + kTile - 1) / kTile;
    std::printf("error %.2f, without anti-aliasing %.2f: a share of %.3f (limit %.3f)\n"
                "worst tile %.2f; at most %.2f worse than without (limit %.2f), %.2f instead of %.2f in the %u x %u pixels from (%zu, %zu)\n%s\n",
                e.rms, without.rms, e.rms / without.rms, share, e.worst_tile, worst, loss, e.tiles[where], without.tiles[where], kTile, kTile,
                where % columns * kTile, where / columns * kTile, ok ? "picture ok" : "picture WRONG");
    return ok;
}

// Slanted stripes, sampled `samples` x `samples` times per pixel, displaced
// by (dx, dy) pixels.
Picture stripes(uint32_t width, uint32_t height, double per_pixel, double dx, double dy)
{
    Picture out = {width, height, {}};
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const double u = (x + 0.5) / per_pixel + dx, v = (y + 0.5) / per_pixel + dy;
            const bool light = std::fmod(u * 0.13 + v * 0.021 + 100, 1.0) < 0.5;
            out.pixels.push_back(light ? glm::dvec3(0.8, 0.7, 0.6) : glm::dvec3(0.1, 0.12, 0.2));
        }
    }
    return out;
}

int self_test(const char* scene)
{
    const Picture large = stripes(640, 384, 4, 0, 0), plain = stripes(160, 96, 1, 0, 0);
    int failures = 0;
    const auto expect = [&](bool ok, const char* what) {
        std::printf("%s: %s\n\n", ok ? "ok" : "FAIL", what);
        failures += !ok;
    };
    const Picture right = shrink(large, 4);
    expect(judge(right, large, plain, 0.35, 3), "the right picture passes");
    expect(!judge(plain, large, plain, 0.35, 3), "one without anti-aliasing does not");
    expect(!judge(shrink(stripes(640, 384, 4, 0.5, 0), 4), large, plain, 0.35, 3), "nor one half a pixel off");
    Picture trail = right;
    for (uint32_t y = 20; y < 60; ++y) {
        for (uint32_t x = 70; x < 80; ++x) trail.at(x, y) = glm::mix(trail.at(x, y), glm::dvec3(0.9, 0.35, 0.05), 0.8);
    }
    expect(!judge(trail, large, plain, 0.9, 3), "nor one with a trail in a small part, good as the rest is");
    expect(!judge(right, plain, plain, 0.35, 3), "sizes that do not fit are refused");
    ModelData data;
    expect(model_load(scene, data) && data.instances.size() == 7 && data.textures.size() == 2, "the test scene is complete");
    return failures;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc == 3 && std::strcmp(argv[1], "--self-test") == 0) return self_test(argv[2]);
    if (argc != 6) {
        std::printf("usage: check_taa <picture.png> <large.png> <plain.png> <share> <loss>\n");
        return 2;
    }
    Picture picture, large, plain;
    if (!load(argv[1], picture) || !load(argv[2], large) || !load(argv[3], plain)) return 1;
    return judge(picture, large, plain, std::atof(argv[4]), std::atof(argv[5])) ? 0 : 1;
}
