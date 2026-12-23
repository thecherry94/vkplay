// Is a picture made of random samples the same as the reference, but for its
// noise? Decided by statistics, not by a tolerance someone found reasonable.
#pragma once

#include "base/pfm.h"
#include "base/reference/tracer.h"

#include <string>
#include <vector>

namespace ref {

// The reference as stored: the mean and the variance of that mean, per pixel.
struct Reference {
    FloatImage mean, variance;
};
Reference to_reference(const Picture& picture);
FloatImage to_image(const Picture& picture);
// <file>.pfm and <file>_variance.pfm
bool reference_read(const std::filesystem::path& file, Reference& out);
bool reference_write(const std::filesystem::path& file, const Reference& reference);

struct RegionResult {
    uint32_t x = 0, y = 0;     // which region, or 0, 0 for the whole picture
    int channel = 0;
    double picture = 0.0, reference = 0.0;    // means
    double error = 0.0;                       // standard error of their difference, noise of both included
    double reference_error = 0.0;             // the reference's part of it
    double z = 0.0;            // difference beyond the allowance, in standard errors, with its sign
};

struct Comparison {
    std::vector<RegionResult> regions;        // regions x regions x 3
    RegionResult whole[3];
    uint32_t grid = 0;
    double limit = 0.0;        // |z| that is too much, corrected for the number of questions asked
    double worst = 0.0;        // largest |z|
    double detectable = 0.0;   // relative bias of the whole picture, in its noisiest colour, that would be found nine times in ten
    // How the z of all regions of a colour are spread: the root of their mean
    // square. Noise alone gives 1; errors too small to stand out widen it.
    double spread[3] = {};
    double spread_z = 0.0;     // the widest one in standard errors, to be held against `limit` like any z
    double detectable_uneven = 0.0;   // relative error of every region, up here and down there, that would be found nine times in ten
    uint32_t broken_pixels = 0;   // not a number, infinite or negative
    bool differs = false;      // more than noise explains
    bool too_noisy = false;    // to say anything: CompareRules::must_find
    bool same = false;         // neither
    std::string error;         // the pictures cannot be compared at all
};

struct CompareRules {
    uint32_t grid = 8;                 // regions along each side
    // Relative differences that are put down to 32-bit arithmetic and not
    // held against the picture: of the whole, and of a region.
    double allowance = 1e-4, region_allowance = 1e-4;
    // The same for regions that are almost black, as a share of the light of
    // the whole picture. There a single rare path is many standard errors, and
    // still far less than the smallest step a screen shows.
    double faint = 1e-4;
    // A picture so noisy that not even a bias of this size would show proves
    // nothing. It does not count as the same: a mistake that makes paths
    // explode must not pass because it is wrong everywhere.
    double must_find = 0.005;
};
Comparison compare(const FloatImage& picture, const Reference& reference, const CompareRules& rules = {});
void print(const Comparison& c);

// A mistake made on purpose, to try the comparison: every second region is too
// bright by this share, the others as much too dark. The whole picture is right.
FloatImage wrong_in_every_region(FloatImage picture, double share, uint32_t grid = CompareRules{}.grid);

// |z| that is exceeded by chance as rarely by the largest of `questions`
// values as 3 is by one (0.27 %).
double limit_for(uint32_t questions);

}   // namespace ref
