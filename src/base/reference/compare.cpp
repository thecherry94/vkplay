#include "base/reference/compare.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ref {

Reference to_reference(const Picture& picture)
{
    Reference r = {to_image(picture), {picture.width, picture.height, {}}};
    for (const Estimate& e : picture.pixels) {
        for (int c = 0; c < 3; ++c) r.variance.rgb.push_back(float(e.variance[c] / double(picture.samples)));
    }
    return r;
}

FloatImage to_image(const Picture& picture)
{
    FloatImage image = {picture.width, picture.height, {}};
    for (const Estimate& e : picture.pixels) {
        for (int c = 0; c < 3; ++c) image.rgb.push_back(float(e.mean[c]));
    }
    return image;
}

namespace {

std::filesystem::path with_ending(std::filesystem::path file, const char* ending)
{
    file += ending;
    return file;
}

}   // namespace

bool reference_read(const std::filesystem::path& file, Reference& out)
{
    return read_pfm(with_ending(file, ".pfm"), out.mean) && read_pfm(with_ending(file, "_variance.pfm"), out.variance);
}

bool reference_write(const std::filesystem::path& file, const Reference& r)
{
    return write_pfm(with_ending(file, ".pfm"), r.mean) && write_pfm(with_ending(file, "_variance.pfm"), r.variance);
}

double limit_for(uint32_t questions)
{
    // Chance that at least one of n independent values exceeds z is
    // 1 - (1 - p(z))^n; p(z) = erfc(z / sqrt 2). Solved by halving.
    const double wanted = std::erfc(3.0 / std::sqrt(2.0));
    double low = 0.0, high = 20.0;
    for (int i = 0; i < 100; ++i) {
        const double z = 0.5 * (low + high);
        const double chance = -std::expm1(questions * std::log1p(-std::erfc(z / std::sqrt(2.0))));
        (chance > wanted ? low : high) = z;
    }
    return high;
}

// book-begin: compare
Comparison compare(const FloatImage& picture, const Reference& reference, const CompareRules& rules)
{
    Comparison c;
    const uint32_t grid = rules.grid;
    c.grid = grid;
    const uint32_t width = picture.width, height = picture.height;
    const auto same_size = [&](const FloatImage& i) { return i.width == width && i.height == height && i.rgb.size() == picture.rgb.size(); };
    if (!same_size(reference.mean) || !same_size(reference.variance)) {
        c.error = "the pictures differ in size";
        return c;
    }
    if (grid == 0 || width / grid < 8 || height / grid < 8) {
        c.error = "too few pixels per region";
        return c;
    }
    const size_t pixels = size_t{width} * height;
    for (size_t i = 0; i < pixels; ++i) {
        const float* p = &picture.rgb[i * 3];
        c.broken_pixels += !(std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]) && p[0] >= 0 && p[1] >= 0 && p[2] >= 0);
    }
    c.limit = limit_for((grid * grid + 1) * 3);
    c.differs = c.broken_pixels > 0;
    if (c.differs) return c;

    const auto judge = [&](RegionResult& r, double variance, double reference_variance, double allowance, double faint) {
        r.error = std::sqrt(variance);
        r.reference_error = std::sqrt(reference_variance);
        const double difference = r.picture - r.reference, allowed = allowance * std::abs(r.reference) + faint;
        const double beyond = std::max(std::abs(difference) - allowed, 0.0);
        r.z = beyond == 0.0 ? 0.0 : std::copysign(beyond / std::max(r.error, 1e-12), difference);
        c.worst = std::max(c.worst, std::abs(r.z));
    };

    // First pass: means, and how much the differences scatter.
    struct Noise {
        double share = 0.0, seen = 0.0, reference = 0.0;   // share of the picture; variances of the region's mean
    };
    std::vector<Noise> noise;
    for (uint32_t gy = 0; gy < grid; ++gy) {
        for (uint32_t gx = 0; gx < grid; ++gx) {
            const uint32_t x0 = gx * width / grid, x1 = (gx + 1) * width / grid, y0 = gy * height / grid, y1 = (gy + 1) * height / grid;
            const double n = double(x1 - x0) * (y1 - y0);
            for (int channel = 0; channel < 3; ++channel) {
                RegionResult r = {.x = gx, .y = gy, .channel = channel};
                double sum = 0.0, squares = 0.0, reference_variance = 0.0;
                for (uint32_t y = y0; y < y1; ++y) {
                    for (uint32_t x = x0; x < x1; ++x) {
                        const size_t at = (size_t{y} * width + x) * 3 + size_t(channel);
                        const double p = picture.rgb[at], q = reference.mean.rgb[at];
                        r.picture += p / n;
                        r.reference += q / n;
                        sum += p - q;
                        squares += (p - q) * (p - q);
                        reference_variance += reference.variance.rgb[at];
                    }
                }
                // The picture does not say how noisy it is. But the
                // differences do: each is the noise of one pixel of both
                // pictures, and how much they scatter within the region
                // gives the error of their mean.
                const double scatter = std::max(squares - sum * sum / n, 0.0) / (n - 1.0);
                noise.push_back({n / double(pixels), scatter / n, reference_variance / (n * n)});
                c.regions.push_back(r);
            }
        }
    }

    // Where light comes from rare bright paths, a picture of few samples may
    // have met none, and looks cleaner than it is. The reference has met
    // them. How many times noisier than it the picture is, is much the same
    // everywhere; no region is believed to be cleaner than that says.
    std::vector<double> ratios;
    for (const Noise& v : noise) {
        if (v.reference > 0.0) ratios.push_back(v.seen / v.reference);
    }
    double noisier = 0.0;
    if (!ratios.empty()) {
        std::nth_element(ratios.begin(), ratios.begin() + ratios.size() / 2, ratios.end());
        noisier = ratios[ratios.size() / 2];
    }

    double light[3] = {};       // of the whole reference
    for (size_t i = 0; i < noise.size(); ++i) light[c.regions[i].channel] += noise[i].share * std::abs(c.regions[i].reference);

    double whole_variance[3] = {}, whole_reference_variance[3] = {};
    for (size_t i = 0; i < noise.size(); ++i) {
        const Noise& v = noise[i];
        RegionResult& r = c.regions[i];
        const double variance = std::max(v.seen, noisier * v.reference);
        judge(r, variance, v.reference, rules.region_allowance, rules.faint * light[r.channel]);
        RegionResult& w = c.whole[r.channel];
        w.channel = r.channel;
        w.picture += v.share * r.picture;
        w.reference += v.share * r.reference;
        whole_variance[r.channel] += v.share * v.share * variance;
        whole_reference_variance[r.channel] += v.share * v.share * v.reference;
    }
    for (int channel = 0; channel < 3; ++channel) {
        RegionResult& w = c.whole[channel];
        judge(w, whole_variance[channel], whole_reference_variance[channel], rules.allowance, 0.0);
        // 1.28 more, so that noise the other way hides it only once in ten.
        // The noisiest colour counts: a mistake may show in that one alone.
        if (w.reference > 0.0) c.detectable = std::max(c.detectable, rules.allowance + (c.limit + 1.2816) * w.error / w.reference);
    }
    c.differs = c.worst > c.limit;
    c.too_noisy = c.detectable > rules.must_find;
    c.same = !c.differs && !c.too_noisy;
    return c;
}
// book-end: compare

void print(const Comparison& c)
{
    if (!c.error.empty()) {
        std::printf("cannot compare: %s\n", c.error.c_str());
        return;
    }
    if (c.broken_pixels > 0) {
        std::printf("%u pixels are not a number, infinite or negative\npictures DIFFER\n", c.broken_pixels);
        return;
    }
    static constexpr const char* kChannels[] = {"red", "green", "blue"};
    const auto line = [](const char* where, const RegionResult& r) {
        std::printf("  %-12s %-5s  picture %.6f  reference %.6f  %+.4f %%  standard error %.4f %% (reference alone %.4f %%)  z %+.1f\n", where,
                    kChannels[r.channel], r.picture, r.reference, r.reference != 0.0 ? 100.0 * (r.picture / r.reference - 1.0) : 0.0,
                    r.reference != 0.0 ? 100.0 * r.error / r.reference : 0.0, r.reference != 0.0 ? 100.0 * r.reference_error / r.reference : 0.0, r.z);
    };
    for (const RegionResult& w : c.whole) line("whole", w);

    std::printf("  largest |z| by region, limit %.2f:\n", c.limit);
    for (uint32_t y = 0; y < c.grid; ++y) {
        std::printf("   ");
        for (uint32_t x = 0; x < c.grid; ++x) {
            double z = 0.0;
            for (uint32_t k = 0; k < 3; ++k) {
                const double v = c.regions[(y * c.grid + x) * 3 + k].z;
                if (std::abs(v) > std::abs(z)) z = v;
            }
            std::printf(" %+7.1f", z);
        }
        std::printf("\n");
    }
    std::vector<RegionResult> worst = c.regions;
    std::sort(worst.begin(), worst.end(), [](const RegionResult& a, const RegionResult& b) { return std::abs(a.z) > std::abs(b.z); });
    for (size_t i = 0; i < std::min<size_t>(worst.size(), 3); ++i) {
        char where[32];
        std::snprintf(where, sizeof(where), "column %u row %u", worst[i].x, worst[i].y);
        line(where, worst[i]);
    }
    std::printf("  smallest bias of the whole picture found nine times in ten: %.3f %%\n", 100.0 * c.detectable);
    // Too noisy is not a difference: a test that wants a mistake to be noticed
    // must not be content with it.
    std::printf("pictures %s (largest |z| %.2f, limit %.2f)\n", c.differs ? "DIFFER" : c.too_noisy ? "TOO NOISY to judge" : "agree", c.worst,
                c.limit);
}

}   // namespace ref
