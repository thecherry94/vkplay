#include <volk.h>

#include <cstdio>

int main()
{
    if (volkInitialize() != VK_SUCCESS) {
        std::fprintf(stderr, "Vulkan loader not found\n");
        return 1;
    }
    const uint32_t version = volkGetInstanceVersion();
    std::printf("Vulkan %u.%u.%u\n", VK_API_VERSION_MAJOR(version), VK_API_VERSION_MINOR(version),
                VK_API_VERSION_PATCH(version));
    return 0;
}
