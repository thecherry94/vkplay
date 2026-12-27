// The jitter and the sharpness of the textures follow the size that is really rendered (enlarging.h), not the mode it goes by the name of. No GPU.
#include "scenes/model/enlarging.h"
#include "scenes/model/model_settings.h"

#include "base/camera.h"

#include <cmath>
#include <cstdio>
#include <set>
#include <utility>

static int g_failures = 0;

static void expect(bool ok, const char* what, VkExtent2D render, double got, double want)
{
    std::printf("%s %ux%u, %s: %.3f, wanted %.3f\n", ok ? "  ok" : "FAIL", render.width, render.height, what, got, want);
    if (!ok) ++g_failures;
}

static void size(VkExtent2D render, int mistake = 0)
{
    const VkExtent2D output = {2560, 1440};
    Enlarging e;
    e.kind = UpscalerKind::RayReconstruction;
    e.output = output;
    SceneFrame frame = {};
    frame.extent = output;
    frame.view = camera_view(CameraPose{});
    frame.proj = camera_projection(60.0f, 16.0f / 9.0f);
    std::set<std::pair<float, float>> places;
    for (uint64_t number = 0; number < 400; ++number) {
        const SceneFrame small = at_render_size(e, frame, render, number, false);
        places.insert({e.jitter.x, e.jitter.y});
        if (small.extent.width != render.width || small.extent.height != render.height) ++g_failures;
    }
    const double share = static_cast<double>(render.width) / output.width, count = std::ceil(8 / (share * share) - 1e-3);
    expect(static_cast<double>(places.size()) == std::max(count, 32.0), "places of the jitter", render, static_cast<double>(places.size()), std::max(count, 32.0));

    ModelSettings settings;
    settings.mistake = mistake;
    FrameData data = {};
    SceneFrame small = at_render_size(e, frame, render, 0, false);
    small.previous = {small.view, small.proj, small.camera_position};
    add_motion(e, small, settings, data);
    expect(std::abs(data.jitter.z - (std::log2(share) - 1)) < 1e-3, "added to the texture level", render, data.jitter.z, std::log2(share) - 1);
}

int main()
{
    size({1280, 720});
    size({960, 540});       // no mode of NVIDIA's
    size({853, 480});
    std::printf("mistake 47, textures as if nothing were enlarged; the next FAIL is wanted\n");
    const int before = g_failures;
    size({960, 540}, 47);
    g_failures = g_failures > before ? before : before + 1;
    if (g_failures == 0) std::printf("all checks passed\n");
    return g_failures;
}
