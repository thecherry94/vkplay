#include "base/shader.h"

#include "base/log.h"
#include "base/platform.h"

#include <fstream>
#include <vector>

bool shader_load(Gpu& gpu, const char* file_name, VkShaderModule& out)
{
    const std::filesystem::path file = executable_dir() / "shaders" / file_name;
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in) {
        log_error("cannot open shader '{}'", file.string());
        return false;
    }
    const std::streamsize size = in.tellg();
    if (size <= 0 || size % 4 != 0) {
        log_error("shader '{}' is not a SPIR-V file", file.string());
        return false;
    }
    std::vector<uint32_t> words(static_cast<size_t>(size) / 4);
    in.seekg(0);
    in.read(reinterpret_cast<char*>(words.data()), size);

    const VkShaderModuleCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = words.size() * sizeof(uint32_t),
        .pCode = words.data(),
    };
    const VkResult result = vkCreateShaderModule(gpu.device, &info, nullptr, &out);
    if (result != VK_SUCCESS) {
        log_error("cannot create a shader module from '{}' (VkResult {})", file.string(), static_cast<int>(result));
        return false;
    }
    return true;
}
