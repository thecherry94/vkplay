// Some things are drawn in two steps: early in a frame rays are sent and the data of this frame are written, late something is laid over the picture that reads
// them. If the first step was left out, the second must not run: it would read addresses that nobody has written, and that costs the graphics card
// (Xid 13 on 2026-12-27; the sparks). No GPU here: no function of Vulkan is loaded, so whoever records anything crashes.
#include "base/fog.h"
#include "base/moving_shadows.h"
#include "base/particles.h"
#include "base/rain.h"
#include "base/realtime_paths.h"
#include "base/steam.h"

#include <cstdio>

int main()
{
    Gpu gpu;
    const GBuffer gbuffer;
    const GpuImage picture;
    const auto alone = [](const char* what, const auto& second_step) {
        std::printf("%s without its first step ...", what);
        std::fflush(stdout);
        second_step();
        std::printf(" draws nothing\n");
    };
    alone("fog", [&] { Fog fog; fog_draw(fog, VK_NULL_HANDLE, 1, nullptr, gbuffer, picture); });
    alone("steam", [&] { Steam steam; steam_draw(steam, VK_NULL_HANDLE, 1, nullptr, gbuffer, picture, nullptr); });
    alone("rain", [&] { RainPass rain; rain_draw(rain, VK_NULL_HANDLE, 1, nullptr, gbuffer, picture); });
    alone("moving shadows", [&] { MovingShadows shadows; shadows.past.exists = true; moving_shadows_lay(shadows, VK_NULL_HANDLE, 1, nullptr, gbuffer, picture); });
    alone("light by paths", [&] { RealtimePaths paths; realtime_compose(gpu, paths, VK_NULL_HANDLE, 1, gbuffer, picture, {}, 0, false); });
    alone("fire and sparks", [&] {
        Particles particles;        // as the frame before has left them
        particles.count = 40, particles.copies = 1, particles.rectangles = 2;
        particles_draw(particles, VK_NULL_HANDLE, 1, nullptr, gbuffer, picture, {}, {}, 0);
    });
    std::printf("all checks passed\n");
    return 0;
}
