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
    double detectable = 0.0;   // relative bias of the whole picture that would be found nine times in ten
    uint32_t broken_pixels = 0;   // not a number, infinite or negative
    bool same = false;
    std::string error;         // the pictures cannot be compared at all
};

// allowance: relative difference that is put down to 32-bit arithmetic and
// not held against the picture.
constexpr double kAllowance = 1e-4;
// A picture so noisy that not even a bias of this size would show proves
// nothing, and counts as different: a mistake that makes paths explode must
// not pass because it is wrong everywhere.
constexpr double kTooNoisy = 0.05;
Comparison compare(const FloatImage& picture, const Reference& reference, uint32_t grid = 8, double allowance = kAllowance);
void print(const Comparison& c);

// |z| that is exceeded by chance as rarely by the largest of `questions`
// values as 3 is by one (0.27 %).
double limit_for(uint32_t questions);

}   // namespace ref
