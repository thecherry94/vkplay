#pragma once

#include "base/gpu.h"

#include <cstddef>
#include <cstdint>
#include <future>
#include <vector>

// A compute pipeline from one entry point of a compiled shader (file name as
// for shader_load). The layout belongs to the caller. `constant` becomes
// specialization constant 0, if the shader has one.
bool compute_pipeline_create(Gpu& gpu, const char* shader_file, const char* entry, VkPipelineLayout layout,
                             VkPipeline& out, uint32_t constant = 0);

// book-begin: soon
// Pipelines that are wanted in the middle of a run: when somebody switches a torch on. No frame waits while the driver makes them, on another thread, unless
// `patient`: then every run has the same pictures.
class SoonPipelines {
public:
    struct Wanted {
        const char *file, *entry;
        uint32_t constant = 0;
    };
    // Whether they are there. The first call has them made; if that fails, the log says so and they never are. The layout must live as long as this.
    bool there(Gpu& gpu, VkPipelineLayout layout, const std::vector<Wanted>& wanted, bool patient);
    VkPipeline operator[](size_t i) const { return made_[i]; }
    void destroy(Gpu& gpu);

private:
    std::vector<VkPipeline> made_;
    std::future<std::vector<VkPipeline>> making_;       // valid until they are done
};
// book-end: soon
