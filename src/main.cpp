#include "gpu.h"
#include "log.h"
#include "options.h"

#include <GLFW/glfw3.h>

#include <cstdio>

int main(int argc, char** argv)
{
    const ParseResult parsed = parse_options(std::span<const char* const>(argv + 1, static_cast<size_t>(argc - 1)));
    if (!parsed.error.empty()) {
        std::fprintf(stderr, "error: %s\n\n%s", parsed.error.c_str(), usage_text());
        return 2;
    }
    const Options& options = parsed.options;
    if (options.help) {
        std::fputs(usage_text(), stdout);
        return 0;
    }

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
    if (!gpu_create(desc, gpu)) {
        glfwTerminate();
        return 1;
    }

    if (!options.list_gpus) log_info("nothing to draw yet");

    gpu_destroy(gpu);
    glfwTerminate();
    return validation_error_count() > 0 ? 3 : 0;
}
