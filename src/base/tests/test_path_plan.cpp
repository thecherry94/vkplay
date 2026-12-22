// How the path tracer splits its work (base/pathtracer.h): every row of every
// sample once and in order, and never more at a time than the limits allow,
// whatever the settings say.
#include "base/pathtracer.h"
#include "base/realtime_paths.h"

#include <cstdio>
#include <vector>

namespace {

int g_failures = 0;

void expect(bool ok, const char* what)
{
    if (!ok && g_failures++ < 20) std::printf("FAIL %s\n", what);
}

void follow(VkExtent2D extent, PathSettings settings, uint32_t samples)
{
    const uint32_t before = static_cast<uint32_t>(g_failures);
    settings.samples = samples;
    const uint32_t bounces = path_settings_checked(settings).bounces, candidates = path_settings_checked(settings).light_candidates;
    PathProgress progress;
    uint32_t next_row = 0, sample = 0, frames = 0;
    uint64_t most_rays = 0, most_segments = 0;
    while (progress.sample < samples && frames < 100000) {
        const std::vector<PathBand> bands = path_bands(progress, extent, settings);
        ++frames;
        uint64_t rays = 0;
        for (const PathBand& band : bands) {
            expect(band.sample == sample && band.first_row == next_row && band.row_count > 0, "bands follow each other");
            next_row += band.row_count;
            expect(next_row <= extent.height, "no band reaches below the picture");
            if (next_row == extent.height) {
                next_row = 0;
                ++sample;
            }
            const uint64_t pixels = uint64_t{extent.width} * band.row_count;
            rays += pixels * path_rays(bounces, candidates);
            most_segments = std::max(most_segments, pixels * path_segments(bounces, candidates));
        }
        most_rays = std::max(most_rays, rays);
        expect(!bands.empty(), "every frame adds something until all samples are there");
        if (bands.empty()) break;
    }
    expect(progress.sample == samples && progress.row == 0, "all samples are taken");
    expect(frames == path_frames(extent, settings, samples), "path_frames foretells the number of frames");
    expect(most_rays <= kMaxPathRaysPerFrame, "rays per frame are limited");
    expect(most_segments <= kMaxPathSegmentsPerDispatch, "segments per dispatch are limited");
    expect(path_bands(progress, extent, settings).empty(), "no work once the samples are there");
    std::printf("%5ux%-5u bounces %10u per frame %10u: %4u frames for %u samples, at most %llu rays per frame, %llu segments per dispatch%s\n",
                extent.width, extent.height, settings.bounces, settings.samples_per_frame, frames, samples,
                static_cast<unsigned long long>(most_rays), static_cast<unsigned long long>(most_segments),
                static_cast<uint32_t>(g_failures) == before ? "" : "  <-- WRONG");
}

// The same for the real-time paths (base/realtime_paths.h): one frame, whole.
void follow_realtime(VkExtent2D extent, RealtimeSettings settings)
{
    const RealtimeSettings s = realtime_settings_checked(settings, extent);
    const uint64_t pixels = uint64_t{extent.width} * extent.height;
    uint32_t next_row = 0;
    for (const PathBand& band : realtime_bands(extent, settings)) {
        expect(band.first_row == next_row && band.row_count > 0 && band.first_row % 8 == 0, "bands follow each other in whole groups");
        next_row += band.row_count;
        const uint64_t segments = uint64_t{extent.width} * band.row_count * path_segments(s.bounces);
        expect(segments <= kMaxPathSegmentsPerDispatch || band.row_count <= 8, "segments per dispatch are limited");
    }
    expect(next_row == extent.height, "the bands cover the picture");
    expect(s.bounces >= 1 && s.bounces <= kMaxRealtimeBounces, "settings within limits");
    expect(s.bounces == 1 || pixels * realtime_rays(s.bounces, s.later_sky_rays) <= kMaxPathRaysPerFrame, "rays per frame are limited");
}

}   // namespace

int main()
{
    for (const VkExtent2D extent : {VkExtent2D{1, 1}, VkExtent2D{960, 540}, VkExtent2D{1283, 717}, VkExtent2D{1920, 1080}, VkExtent2D{7680, 4320}}) {
        for (const uint32_t bounces : {0u, 1u, 3u, 8u, 4000000000u}) {
            for (const bool more : {false, true}) follow_realtime(extent, {.bounces = bounces, .later_sky_rays = more});
        }
    }
    expect(realtime_settings_checked({}, {1920, 1080}).bounces == RealtimeSettings{}.bounces, "nothing is cut at 1920x1080");

    for (const VkExtent2D extent : {VkExtent2D{1, 1}, VkExtent2D{64, 64}, VkExtent2D{1283, 717}, VkExtent2D{1920, 1080},
                                    VkExtent2D{3840, 2160}, VkExtent2D{16384, 16384}}) {
        follow(extent, {}, 3);
        follow(extent, {.bounces = 0, .samples_per_frame = 0}, 3);
        follow(extent, {.bounces = 4'000'000'000u, .samples_per_frame = 4'000'000'000u}, 5);
        follow(extent, {.bounces = 1, .samples_per_frame = 7}, 20);
        follow(extent, {.light_candidates = 8}, 3);
        follow(extent, {.bounces = 16, .light_candidates = 4'000'000'000u}, 3);
    }
    // One frame shows every pixel at least once at the working size.
    PathProgress progress;
    path_bands(progress, {1920, 1080}, {});
    expect(progress.sample == 1 && progress.row == 0, "1920x1080 gets a whole sample per frame");
    // One picture per frame, whatever is asked for: whole, and within the limits.
    for (const VkExtent2D extent : {VkExtent2D{960, 540}, VkExtent2D{1920, 1080}, VkExtent2D{3840, 2160}}) {
        for (const PathSettings& wanted : {PathSettings{}, PathSettings{.bounces = 16, .samples_per_frame = 64}}) {
            const PathSettings s = path_settings_one_frame(wanted, extent);
            PathProgress all;
            uint64_t rays = 0;
            for (const PathBand& band : path_bands(all, extent, s)) rays += uint64_t{extent.width} * band.row_count * path_rays(s.bounces);
            expect(all.sample == s.samples && all.row == 0, "finished in one frame");
            expect(rays <= kMaxPathRaysPerFrame, "one frame keeps to the limit");
            std::printf("%5ux%-5u in one frame: %u samples, %u bounces\n", extent.width, extent.height, s.samples, s.bounces);
        }
    }
    expect(path_settings_one_frame({}, {1920, 1080}).bounces == 8, "nothing is taken away where there is no need");
    // Choosing lamps costs extra, not choosing any changes nothing.
    expect(path_rays(8) == 25 && path_segments(8) == 9, "without lamps the plan is what it was");
    expect(path_rays(8, 1) == 41 && path_rays(8, 32) == 65 && path_segments(8, 1) == 15, "lamps count");
    expect(path_settings_checked({.light_candidates = 99}).light_candidates == kMaxLightCandidates, "candidates have a limit");
    expect(path_settings_checked({.light_candidates = 8, .furnace = true}).light_candidates == 0, "nothing glows in the furnace");
    if (g_failures == 0) std::printf("all path plan tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
