// The automatic exposure on the CPU: auto_exposure.slang translated to C++.
// Used by test_auto_exposure and camera_on_cpu.
#pragma once

#include "base/auto_exposure.h"
#include "base/tests/cpu_shader.h"

extern "C" void cs_measure(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_gather(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_adapt(CpuGroups* groups, void* entry_parameters, void* globals);

// The passes of auto_exposure_draw, in the same order.
class CpuExposure {
public:
    struct Answer {
        float stops, brightness, factor;
    };
    Answer frame(CpuImage& picture, const ExposureSettings& settings, float dt, bool at_once)
    {
        const VkExtent2D size = {picture.width, picture.height};
        const ExposurePush values = exposure_push(size, settings, dt, at_once);
        // Addresses are ordinary pointers here.
        glm::vec2 report(0);
        ExposurePush push = values;
        push.memory = reinterpret_cast<uint64_t>(&memory);
        push.report = reinterpret_cast<uint64_t>(&report);
        struct {
            const ExposurePush* push;
            CpuImage* picture;
            void* between;
        } globals = {&push, &picture, nullptr};
        const auto groups = [](uint32_t pixels) { return ((pixels + 3) / 4 + 7) / 8; };
        CpuGroups all = {{0, 0, 0}, {groups(size.width), groups(size.height), 1}}, one = {{0, 0, 0}, {1, 1, 1}};
        cs_measure(&all, nullptr, &globals);
        cs_gather(&one, nullptr, &globals);
        cs_adapt(&one, nullptr, &globals);
        return {report.x, report.y, memory.factor};
    }
    ExposureMemory memory = {.factor = 1.0f, .red = 1.0f, .green = 1.0f, .blue = 1.0f};
};
