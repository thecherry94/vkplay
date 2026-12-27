// Reads which abilities of a GPU the compiled shaders ask for, and compares
// them with what gpu.cpp switches on. A shader that uses something that is
// not switched on may do anything; and slangc sometimes reaches for more
// than the source shows (f16tof32 brings in types of 16 bits). No GPU.
//   test_shader_capabilities <folder with .spv files>
#include "base/platform.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

// Numbers from the SPIR-V specification. Whoever adds one here has to add the
// feature to gpu.cpp (device-features) first.
constexpr uint32_t kSwitchedOn[] = {
    1,      // Shader: every GPU
    49,     // StorageImageExtendedFormats: shaderStorageImageExtendedFormats
    50,     // ImageQuery: every GPU, no feature (GetDimensions in lake_paths)
    4427,   // DrawParameters: shaderDrawParameters
    4472,   // RayQueryKHR: rayQuery
    5301,   // ShaderNonUniform: Vulkan 1.2 has it
    5302,   // RuntimeDescriptorArray: runtimeDescriptorArray
    5307,   // SampledImageArrayNonUniformIndexing: shaderSampledImageArrayNonUniformIndexing
    5347,   // PhysicalStorageBufferAddresses: bufferDeviceAddress
    5379,   // DemoteToHelperInvocation: shaderDemoteToHelperInvocation
};

// Abilities that no feature switches on: a GPU has them or not. gpu.cpp asks, and only then is the file loaded. It asks
// for one stage of the pipeline, and a GPU may refuse a file that has entry points of others beside it, whatever those do.
struct Asked {
    const char* file;
    uint32_t capability, stage;
};
constexpr Asked kAskedFor[] = {
    {"flames_shared.spv", 68, 4},   // GroupNonUniformQuad in fragment shaders: Gpu::quads_share
};

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    int files = 0, failures = 0;
    for (const auto& entry : std::filesystem::directory_iterator(argv[1])) {
        if (entry.path().extension() != ".spv") continue;
        std::vector<uint8_t> bytes;
        if (!read_file(entry.path(), bytes)) return 1;
        std::vector<uint32_t> words(bytes.size() / 4);
        std::memcpy(words.data(), bytes.data(), words.size() * 4);
        ++files;
        const std::string name = path_text(entry.path().filename());
        // Five words of header; then instructions, each beginning with its
        // length (upper half) and its kind. 17: OpCapability, 15: OpEntryPoint.
        for (size_t i = 5; i + 1 < words.size() && (words[i] >> 16) != 0; i += words[i] >> 16) {
            if ((words[i] & 0xffff) == 15 && std::any_of(std::begin(kAskedFor), std::end(kAskedFor), [&](const Asked& a) { return name == a.file && words[i + 1] != a.stage; })) {
                std::printf("FAIL %s has an entry point of stage %u, for which nobody asked the device\n", name.c_str(), words[i + 1]);
                ++failures;
            }
            if ((words[i] & 0xffff) != 17) continue;
            if (std::find(std::begin(kSwitchedOn), std::end(kSwitchedOn), words[i + 1]) != std::end(kSwitchedOn)) continue;
            if (std::any_of(std::begin(kAskedFor), std::end(kAskedFor), [&](const Asked& a) { return name == a.file && words[i + 1] == a.capability; })) continue;
            std::printf("FAIL %s needs capability %u, which the device does not switch on\n",
                        name.c_str(), words[i + 1]);
            ++failures;
        }
    }
    std::printf("%d shaders read\n", files);
    return failures == 0 && files > 0 ? 0 : 1;
}
