// What covers the ground in squares: twelve kinds, each in three sizes. A square of one metre has every blade; those of four and of eight have fewer and wider ones, for who looks from afar.
// How much light each kind gives back as a whole is measured, not guessed: tools/measure/canopy.py.
#include "plants.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <tuple>

namespace land {

namespace {

constexpr std::array<const char*, kGrowing> kNames = {"tall", "flowers", "lush", "dry", "buttercups", "sorrel", "lawn", "mown", "hay", "barley", "wheat", "maize"};
constexpr int kMaize = 11;

// book-begin: sheet-colours
// What the land is painted with where nothing stands on it, and below squares that are thinner: how much of the light that falls on each kind comes back, in the mean of a look from
// above and three from 20 degrees over the ground. Measured with tools/measure/canopy.py; a field's own leaves are two to three times as bright, but most of the light that gets in among them stays there.
constexpr std::array<vec3, kGrowing> kSheets = {vec3(0.053f, 0.073f, 0.028f), {0.059f, 0.077f, 0.031f}, {0.048f, 0.077f, 0.028f}, {0.061f, 0.075f, 0.030f}, {0.059f, 0.078f, 0.025f}, {0.054f, 0.072f, 0.027f},
                                                {0.061f, 0.075f, 0.029f}, {0.081f, 0.088f, 0.037f}, {0.090f, 0.089f, 0.039f}, {0.097f, 0.081f, 0.039f}, {0.047f, 0.056f, 0.027f}, {0.082f, 0.079f, 0.041f}};
// book-end: sheet-colours

}   // namespace

vec3 sheet_color(int kind) { return kSheets[static_cast<size_t>(kind)]; }
const char* grown_name(int kind) { return kNames[static_cast<size_t>(kind)]; }

GrownSize grown_size(int kind, int size)
{
    if (kind >= kFirstCrop) {
        static constexpr float kDensity[] = {1, 0.30f, 0.075f}, kMetres[] = {1, 4, 8};
        return {kind == kMaize ? std::array{1.5f, 4.5f, 9.0f}[static_cast<size_t>(size)] : kMetres[size], kDensity[size], size ? Look::Far : Look::Near, size ? 2 : 3};
    }
    if (kind == kLawn) return size == 0 ? GrownSize{1, 1, Look::Near, 8} : size == 1 ? GrownSize{4, 0.20f, Look::Far, 2} : GrownSize{8, 0.075f, Look::Far, 1};
    return size == 0 ? GrownSize{1, 1, Look::Near, 3} : size == 1 ? GrownSize{4, 0.30f, Look::Far, 2} : GrownSize{8, 0.075f, Look::Far, 1};
}

std::vector<Part> grown_square(int kind, int size, int which, int wheel)
{
    const GrownSize of = grown_size(kind, size);
    std::vector<Part> parts;
    if (kind >= kFirstCrop) {
        const Crop crop = static_cast<Crop>(static_cast<int>(Crop::Mown) + kind - kFirstCrop);
        return crop_square(crop, of.metres, static_cast<uint64_t>(100 * static_cast<int>(crop) + 10 * size + which), of.density, wheel);
    }
    sward(parts, kind == kLawn ? Sward::Short : static_cast<Sward>(kind), of.metres, static_cast<uint64_t>(1000 * (size == 0 ? 1 : size + 3) + 100 * kind + which), of.density, of.look);
    return parts;
}

int grown_mesh(int kind, int size, int which, int wheel)
{
    static std::map<std::tuple<int, int, int, int>, int> made;
    const auto [found, isnew] = made.try_emplace({kind, size, which, wheel});
    if (!isnew) return found->second;
    found->second = file().mesh("grown", grown_square(kind, size, which, wheel));
    if (kind < kFirstCrop && size == 0) file().bends_in_wind(found->second, 1);
    return found->second;
}

// A field of one kind, 12 to 18 metres wide, so that light can be sent at it, on ground of one colour. That below 0: on earth; above 1: on what the land is painted with there. size 3: the ground alone.
bool write_field(int kind, int size, vec3 ground, const std::filesystem::path& dir)
{
    ModelFile& f = file();
    const float wide = (size == 2 ? 2 : 3) * grown_size(kind, std::clamp(size, 1, 2)).metres;
    f.material({.name = "floor", .color = ground.x > 1 ? sheet_color(kind) : glm::max(ground, vec3(0)), .roughness = 1, .bare = true});
    f.object("ground", {{ground.x >= 0 ? "floor" : kind < kFirstCrop ? "soil" : kind < kFirstCrop + 2 ? "cut grass" : "field soil", finish(sheet(8, 8, [](float u, float v) { return vec3(60 * u - 30, 0, 30 - 60 * v); }, [](float u, float v) { return vec2(u, v) * 30.0f; }))}});
    if (size < 3) {
        const GrownSize of = grown_size(kind, size);
        std::vector<int> made;
        for (int i = 0; i < of.different; ++i) made.push_back(f.mesh("square", grown_square(kind, size, i, -1)));
        Rng rng(5);
        for (float z = of.metres / 2; z < wide; z += of.metres) for (float x = of.metres / 2; x < wide; x += of.metres) {
            const float turn = kind >= kFirstCrop ? 180.0f * static_cast<float>(rng.next() % 2) : 90.0f * static_cast<float>(rng.next() % 4);
            stand("square", made[rng.next() % made.size()], {.at = {x - wide / 2, 0, z - wide / 2}, .turn = turned(turn)});
        }
        all_stand();
    }
    return f.write(dir, std::string("field_") + grown_name(kind) + "_" + std::to_string(size), "make_land");
}

}   // namespace land
