#include "app.h"

#include "gpu.h"
#include "image_io.h"
#include "log.h"
#include "renderer.h"

#include <GLFW/glfw3.h>

namespace {

// Renders options.frames frames and writes the last one as a PNG.
bool run_screenshot(const Options& options, Gpu& gpu)
{
    Renderer renderer;
    if (!renderer_create(gpu, {options.width, options.height}, renderer)) return false;

    bool ok = true;
    for (uint32_t frame = 0; ok && frame < options.frames; ++frame) {
        ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) { renderer_draw(renderer, cmd); });
    }

    std::vector<uint8_t> pixels;
    ok = ok && renderer_read_pixels(gpu, renderer, pixels);
    ok = ok && write_png(options.screenshot_path, options.width, options.height, pixels.data());
    if (ok) log_info("wrote {} ({}x{})", options.screenshot_path, options.width, options.height);

    renderer_destroy(gpu, renderer);
    return ok;
}

bool run(const Options& options, Gpu& gpu)
{
    if (options.list_gpus) return true;
    if (!options.screenshot_path.empty()) return run_screenshot(options, gpu);
    log_error("windowed mode not implemented yet");
    return false;
}

}   // namespace

int app_run(const Options& options)
{
    log_open("vkplay.log");
    if (!glfwInit()) {
        log_error("GLFW could not be initialised");
        return 1;
    }

#ifdef NDEBUG
    const bool debug_build = false;
#else
    const bool debug_build = true;
#endif
    const GpuDesc desc = {
        .validate = options.validate || debug_build,
        .validate_required = options.validate,
        .selector = options.gpu,
    };
    Gpu gpu;
    bool ok = gpu_create(desc, gpu);
    if (ok) {
        ok = run(options, gpu);
        gpu_destroy(gpu);
    }
    glfwTerminate();

    if (!ok) return 1;
    if (validation_error_count() > 0) {
        log_error("{} validation error(s) were reported", validation_error_count());
        return 3;
    }
    return 0;
}
