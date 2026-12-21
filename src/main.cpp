#include "log.h"
#include "options.h"

#include <volk.h>

#include <cstdio>

int main(int argc, char** argv)
{
    const ParseResult parsed = parse_options(std::span<const char* const>(argv + 1, static_cast<size_t>(argc - 1)));
    if (!parsed.error.empty()) {
        std::fprintf(stderr, "error: %s\n\n%s", parsed.error.c_str(), usage_text());
        return 2;
    }
    if (parsed.options.help) {
        std::fputs(usage_text(), stdout);
        return 0;
    }

    log_open("vkplay.log");
    if (volkInitialize() != VK_SUCCESS) {
        log_error("Vulkan loader not found");
        return 1;
    }
    const uint32_t version = volkGetInstanceVersion();
    log_info("Vulkan {}.{}.{}", VK_API_VERSION_MAJOR(version), VK_API_VERSION_MINOR(version),
             VK_API_VERSION_PATCH(version));
    return 0;
}
