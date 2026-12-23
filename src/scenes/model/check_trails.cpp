// Test tool: do things that move leave trails?
//   check_trails <film> <still> <old> <count> <all> <tile> <late> [<map.png> [<mask.png>]]
// `film`1.png to `film``count`.png are the last pictures of runs in which things
// move. The others show moments held still for as long: `still` the same moment
// as the film, `old` one a few frames earlier. All have random numbers of their
// own. At most `all` per cent of the old picture may still shine through where
// the picture has changed since, and at most `tile` per cent within any tile.
// Light that glides over a wall changes no pixel by much. So it is judged in
// blocks of 8 x 8 pixels: it may be at most `late` frames late (0: any number),
// if `old` is 15 frames older than the film. Where nothing but light changes, that alone counts.
// The map shows the first film, the first still, and four times their
// difference. Only what is white in the mask counts, if there is one:
// realtime_on_cpu --mirrored-mask makes one of what moves in mirrors.
//   check_trails --self-test
// judges pictures made up here.
#include "base/image_io.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <vector>

#include <glm/glm.hpp>

namespace {

constexpr uint32_t kTile = 32;
constexpr double kChanged = 24;         // steps of 255 that count as a change
constexpr size_t kEnoughInTile = 48;    // pixels
constexpr uint32_t kBlock = 8;
constexpr double kOlder = 15;           // frames between `old` and the film
constexpr double kGlowing = 250;        // a lamp itself, or its mirror image: brighter than can be shown

struct Shown {
    uint32_t width = 0, height = 0;
    std::vector<glm::dvec3> pixels;     // as stored, 0 to 255: what somebody sees
};

bool load(const std::string& file, Shown& out)
{
    std::vector<uint8_t> rgba;
    if (!read_image(file, out.width, out.height, rgba)) return false;
    for (size_t i = 0; i + 3 < rgba.size(); i += 4) out.pixels.push_back({rgba[i], rgba[i + 1], rgba[i + 2]});
    return true;
}

// book-begin: trail-share
// How much of the old picture is left in the film. Were the film a mixture,
// still + share * (old - still), this would find `share`. Noise is no mixture:
// it points towards the old picture as often as away from it. That needs two
// pictures of the still moment. With one, its own noise would stand on both
// sides of the product, and look like a trail.
struct Share {
    double product = 0, square = 0;
    size_t pixels = 0;
    void add(glm::dvec3 film, glm::dvec3 still_a, glm::dvec3 still_b, glm::dvec3 old)
    {
        const glm::dvec3 change = old - still_b;
        product += glm::dot(film - still_a, change);
        square += glm::dot(change, change);
        ++pixels;
    }
    double percent() const { return square > 0 ? 100 * product / square : 0; }
    double contrast() const { return pixels > 0 ? std::sqrt(square / (3.0 * static_cast<double>(pixels))) : 0; }
};
// book-end: trail-share

struct Set {
    Shown film, still, old;
};
using Mask = std::vector<uint8_t>;      // one per pixel; empty: everything counts

// Whether something else is seen here than a moment ago. Judged by all sets
// together and the mean of 3 x 3 pixels: noise alone must not count. Without
// the still picture of set `but`: where that one happens to differ from the
// old picture, the film does not, and choosing such places looks like a trail.
bool has_changed(const std::vector<Set>& sets, size_t but, uint32_t x, uint32_t y)
{
    const size_t width = sets[0].film.width;
    if (x < 1 || y < 1 || x + 1 >= width || y + 1 >= sets[0].film.height) return false;
    glm::dvec3 old(0), still(0);
    for (size_t n = 0; n < sets.size(); ++n) {
        for (uint32_t j = y - 1; j <= y + 1; ++j) {
            for (uint32_t i = x - 1; i <= x + 1; ++i) {
                old += sets[n].old.pixels[j * width + i];
                if (n != but) still += sets[n].still.pixels[j * width + i];
            }
        }
    }
    const double n = static_cast<double>(sets.size());
    const glm::dvec3 change = glm::abs(old / (9 * n) - still / (9 * (n - 1)));
    return std::max({change.r, change.g, change.b}) >= kChanged;
}

// One estimate from each set of pictures, whose noise has nothing to do with
// that of the others. How far they lie apart tells how much to believe them.
struct Estimate {
    double percent = 0, unsure = 0;     // unsure: one standard error
    double contrast = 0, pixels = 0;
    // What is left for certain. A filter's noise comes in patches, and in a
    // small place a few of them can look like anything.
    double certain() const { return std::max(std::abs(percent) - 2 * unsure, 0.0); }
};
Estimate estimate(const std::vector<Share>& sets)
{
    Estimate e;
    Share together;
    for (const Share& s : sets) {
        together.product += s.product;
        together.square += s.square;
        together.pixels += s.pixels;
    }
    const double n = static_cast<double>(sets.size());
    e.percent = together.percent();
    e.contrast = together.contrast();
    e.pixels = static_cast<double>(together.pixels) / n;
    for (const Share& s : sets) e.unsure += (s.percent() - e.percent) * (s.percent() - e.percent);
    e.unsure = std::sqrt(e.unsure / (n * (n - 1)));
    return e;
}

// book-begin: late
// In blocks the noise is small enough that no change has to be left out. What
// is old by L frames contains L / 15 of what was there 15 frames ago, as long
// as the change is even.
struct Late {
    double frames = 0, unsure = 0;      // unsure: one standard error; infinite if the light has not changed for certain
    double off = 0;                     // by how many steps of 255 the light is wrong
    double change = 0;                  // and by how many it changes in 15 frames
};
Late lateness(const std::vector<Set>& sets, const Mask& mask = {})
{
    const uint32_t width = sets[0].film.width, columns = width / kBlock, rows = sets[0].film.height / kBlock;
    const auto mean = [&](const Shown& s, uint32_t block, bool& glows) {
        glm::dvec3 sum(0);
        for (uint32_t i = 0; i < kBlock * kBlock; ++i) {
            const glm::dvec3 c = s.pixels[size_t{block / columns * kBlock + i / kBlock} * width + block % columns * kBlock + i % kBlock];
            glows = glows || std::max({c.r, c.g, c.b}) >= kGlowing;
            sum += c;
        }
        return sum / double(kBlock * kBlock);
    };
    const size_t n = sets.size();
    std::vector<Share> shares(n);
    double off = 0, change = 0, count = 0;
    for (uint32_t block = 0; block < columns * rows; ++block) {
        uint32_t counts = 0;
        for (uint32_t i = 0; i < kBlock * kBlock; ++i) {
            counts += mask.empty() || mask[size_t{block / columns * kBlock + i / kBlock} * width + block % columns * kBlock + i % kBlock] != 0;
        }
        if (counts < kBlock * kBlock / 2) continue;
        bool glows = false;
        std::vector<glm::dvec3> film, still, old;
        for (const Set& s : sets) {
            film.push_back(mean(s.film, block, glows));
            still.push_back(mean(s.still, block, glows));
            old.push_back(mean(s.old, block, glows));
        }
        if (glows) continue;
        // Each product of two sets, so that no noise is multiplied with itself.
        for (size_t i = 0; i < n; ++i) {
            const size_t j = (i + 1) % n;
            shares[i].product += glm::dot(film[i] - still[i], old[i] - still[j]);
            shares[i].square += glm::dot(old[i] - still[i], old[j] - still[j]);
            off += glm::dot(film[i] - still[i], film[j] - still[j]);
            count += 3;
        }
    }
    for (const Share& s : shares) change += s.square;
    double scatter = 0;
    for (const Share& s : shares) scatter += (s.square - change / double(n)) * (s.square - change / double(n));
    const bool changed = change > 3 * std::sqrt(scatter * double(n) / double(n - 1));       // three standard errors of the sum
    const Estimate e = estimate(shares);
    return {e.percent / 100 * kOlder, changed ? e.unsure / 100 * kOlder : std::numeric_limits<double>::infinity(),
            std::sqrt(std::max(off / count, 0.0)), std::sqrt(std::max(change / count, 0.0))};
}
// book-end: late

bool judge(const std::vector<Set>& sets, double most, double most_in_tile, double most_late = 0, const Mask& mask = {})
{
    const uint32_t width = sets[0].film.width, height = sets[0].film.height;
    for (const Set& set : sets) {
        for (const Shown* s : {&set.film, &set.still, &set.old}) {
            if (s->width != width || s->height != height || s->pixels.empty()) {
                std::printf("the sizes of the pictures do not fit together\n");
                return false;
            }
        }
    }
    if (!mask.empty() && mask.size() != size_t{width} * height) {
        std::printf("the size of the mask does not fit\n");
        return false;
    }
    const uint32_t columns = (width + kTile - 1) / kTile, rows = (height + kTile - 1) / kTile;
    std::vector<Share> all(sets.size());
    std::vector<std::vector<Share>> tiles(size_t{columns} * rows, all);
    for (size_t n = 0; n < sets.size(); ++n) {
        const Set& set = sets[n];
        const Shown& still_b = sets[(n + 1) % sets.size()].still;       // the next set's, to save pictures
        for (size_t i = 0; i < set.film.pixels.size(); ++i) {
            const uint32_t x = static_cast<uint32_t>(i % width), y = static_cast<uint32_t>(i / width);
            if ((!mask.empty() && !mask[i]) || !has_changed(sets, n, x, y)) continue;
            for (Share* s : {&all[n], &tiles[y / kTile * columns + x / kTile][n]}) s->add(set.film.pixels[i], set.still.pixels[i], still_b.pixels[i], set.old.pixels[i]);
        }
    }
    const Estimate whole = estimate(all);
    std::printf("%.0f pixels have changed (%.2f %%), by %.0f steps of 255\n", whole.pixels, 100.0 * whole.pixels / (width * height), whole.contrast);
    // The light first: it can glide without any pixel changing by much.
    const Late late = lateness(sets, mask);
    std::printf("light is %.1f frames late, give or take %.1f (limit %.1f), and off by %.2f steps; in 15 frames it changes by %.2f\n", late.frames, late.unsure,
                most_late, late.off, late.change);
    // Less than nothing would be a mistake, too: a past from the wrong side.
    const bool in_time = most_late == 0 || std::abs(late.frames) - 2 * late.unsure <= most_late;
    if (whole.pixels < 0.002 * width * height) {
        const bool light_tells = most_late > 0 && late.unsure <= most_late / 2;     // a soft shadow alone, for example
        std::printf(light_tells ? "too little has moved to leave trails, only the light counts\ntrails %s\n" : "too little has moved, this says nothing\n",
                    in_time ? "ok" : "WRONG");
        return light_tells && in_time;
    }
    std::printf("of the old picture %.2f %% are left, give or take %.2f (limit %.2f)\n", whole.percent, whole.unsure, most);
    if (whole.unsure > most / 2 || (most_late > 0 && late.unsure > most_late / 2)) {
        std::printf("too noisy, this says nothing\n");
        return false;
    }
    Estimate worst;
    size_t where = tiles.size();
    for (size_t t = 0; t < tiles.size(); ++t) {
        if (std::any_of(tiles[t].begin(), tiles[t].end(), [](const Share& s) { return s.pixels < kEnoughInTile; })) continue;
        const Estimate e = estimate(tiles[t]);
        if (where < tiles.size() && e.certain() <= worst.certain()) continue;
        worst = e;
        where = t;
    }
    if (where < tiles.size()) {
        std::printf("most for certain in the %u x %u pixels from (%zu, %zu): %.2f %%, give or take %.2f (at least %.2f, limit %.2f), of %.0f steps in %.0f pixels\n", kTile,
                    kTile, where % columns * kTile, where / columns * kTile, worst.percent, worst.unsure, worst.certain(), most_in_tile, worst.contrast, worst.pixels);
    }
    const bool ok = whole.certain() <= most && worst.certain() <= most_in_tile && in_time;
    std::printf("trails %s\n", ok ? "ok" : "WRONG");
    return ok;
}

bool write_map(const char* file, const Shown& film, const Shown& still)
{
    std::vector<uint8_t> rgba;
    const auto add = [&](glm::dvec3 c) {
        for (int i = 0; i < 3; ++i) rgba.push_back(static_cast<uint8_t>(std::clamp(c[i], 0.0, 255.0) + 0.5));
        rgba.push_back(255);
    };
    for (const glm::dvec3& c : film.pixels) add(c);
    for (const glm::dvec3& c : still.pixels) add(c);
    for (size_t i = 0; i < film.pixels.size(); ++i) add(glm::abs(film.pixels[i] - still.pixels[i]) * 4.0);
    return write_png(file, film.width, film.height * 3, rgba.data());
}

// A light disc before a dark wall, `at` pixels from the left; `trail` of the
// picture with the disc 8 pixels further back shines through. With grain, and
// with patches as a filter leaves them.
Shown disc(double at, double trail, uint32_t seed)
{
    Shown out = {256, 144, {}};
    std::mt19937 random(seed);
    std::normal_distribution<double> noise(0, 6);
    std::vector<glm::dvec3> patches(size_t{256} / 8 * (144 / 8));
    for (glm::dvec3& p : patches) p = 1.5 * glm::dvec3(noise(random), noise(random), noise(random));
    const auto shown = [](double x, double y, double middle) { return std::hypot(x - middle, y - 70) < 30 ? glm::dvec3(200, 150, 60) : glm::dvec3(40, 40, 70); };
    for (uint32_t y = 0; y < out.height; ++y) {
        for (uint32_t x = 0; x < out.width; ++x) {
            const glm::dvec3 c = glm::mix(shown(x, y, at), shown(x, y, at - 8), trail) + patches[size_t{y} / 8 * 32 + x / 8] +
                                 glm::dvec3(noise(random), noise(random), noise(random));
            out.pixels.push_back(glm::round(glm::clamp(c, 0.0, 255.0)));
        }
    }
    return out;
}

std::vector<Set> discs(double trail, double old_at = 92)
{
    std::vector<Set> sets;
    for (uint32_t i = 0; i < 4; ++i) sets.push_back({disc(100, trail, 10 * i + 1), disc(100, 0, 10 * i + 2), disc(old_at, 0, 10 * i + 3)});
    return sets;
}

int self_test()
{
    int failures = 0;
    const auto expect = [&](bool ok, const char* what) {
        std::printf("%s: %s\n\n", ok ? "ok" : "FAIL", what);
        failures += !ok;
    };
    expect(judge(discs(0), 2, 4), "a film without a trail passes, noisy as it is");
    expect(!judge(discs(0.05), 2, 4), "one with 5 % of the past does not");
    expect(judge(discs(0.05), 6, 7) && !judge(discs(0.05), 3, 7), "and 5 % is about what is found");
    std::vector<Set> partly = discs(0);
    for (uint32_t i = 0; i < 4; ++i) {
        const Shown trail = disc(100, 0.3, 50 + i);
        for (uint32_t y = 64; y < 96; ++y) {
            for (uint32_t x = 64; x < 96; ++x) partly[i].film.pixels[size_t{y} * 256 + x] = trail.pixels[size_t{y} * 256 + x];
        }
    }
    expect(!judge(partly, 20, 15), "nor one with a trail in a small part");
    expect(!judge(discs(-0.05), 2, 4), "nor one that is ahead");
    expect(!judge(discs(0, 100), 2, 4), "where nothing has moved, nothing is proven");
    // Nothing moves, light gets brighter, and in the film is half way there.
    const auto lit = [&](double film, double still = 60, double contrast = 1) {
        std::vector<Set> sets = discs(0, 100);
        const auto brighter = [&](Shown& s, double by) {
            for (size_t i = 0; i < s.pixels.size(); ++i) s.pixels[i] = contrast * s.pixels[i] + by * static_cast<double>(i % s.width) / s.width;
        };
        for (Set& s : sets) {
            brighter(s.film, film);
            brighter(s.still, still);
            brighter(s.old, 0);
        }
        return sets;
    };
    expect(judge(lit(60), 5, 10, 2) && !judge(lit(30), 60, 80, 7) && judge(lit(30), 60, 80, 8), "light that is 7.5 frames late");
    expect(judge(lit(5, 10, 0.2), 1, 1, 8) && !judge(lit(5, 10, 0.2), 1, 1, 7), "the same where no pixel changes by much");
    const Late nothing = lateness(discs(0, 100));
    expect(std::isinf(nothing.unsure), "where the light has not changed, nobody can say how late it is");
    // A mask that hides the place with the trail, and one that shows only that.
    Mask all_but(size_t{256} * 144, 1), only(size_t{256} * 144, 0);
    for (uint32_t y = 64; y < 96; ++y) {
        for (uint32_t x = 64; x < 96; ++x) all_but[size_t{y} * 256 + x] = 0, only[size_t{y} * 256 + x] = 1;
    }
    expect(judge(partly, 2, 15, 0, all_but) && !judge(partly, 20, 90, 0, only), "a mask chooses what counts");
    std::vector<Set> two = discs(0);
    two[1].old = {128, 72, std::vector<glm::dvec3>(128 * 72)};
    expect(!judge(two, 2, 4), "sizes that do not fit are refused");
    return failures;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::strcmp(argv[1], "--self-test") == 0) return self_test();
    const int count = argc >= 8 && argc <= 10 ? std::atoi(argv[4]) : 0;
    if (count < 2 || count > 16) {
        std::printf("usage: check_trails <film> <still> <old> <count: 2 to 16> <all> <tile> <late> [<map.png> [<mask.png>]]\n");
        return 2;
    }
    std::vector<Set> sets(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const std::string ending = std::to_string(i + 1) + ".png";
        if (!load(argv[1] + ending, sets[i].film) || !load(argv[2] + ending, sets[i].still) || !load(argv[3] + ending, sets[i].old)) return 1;
    }
    Mask mask;
    if (argc == 10) {
        Shown white;
        if (!load(argv[9], white)) return 1;
        for (const glm::dvec3& c : white.pixels) mask.push_back(c.r > 127);
        std::printf("the mask leaves %.1f %% of the picture\n", 100.0 * static_cast<double>(std::count(mask.begin(), mask.end(), 1)) / static_cast<double>(mask.size()));
    }
    const bool ok = judge(sets, std::atof(argv[5]), std::atof(argv[6]), std::atof(argv[7]), mask);
    const Shown &film = sets[0].film, &still = sets[0].still;
    if (argc >= 9 && film.pixels.size() == still.pixels.size() && !write_map(argv[8], film, still)) return 1;
    return ok ? 0 : 1;
}
