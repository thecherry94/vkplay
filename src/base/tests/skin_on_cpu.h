// The deformation of skins without a GPU: shaders/skin.slang, translated to
// C++. Link with vkplay_shader_on_cpu(... skin.slang cs_skin).
#pragma once

#include "base/skin.h"
#include "base/tests/cpu_shader.h"

#include <span>
#include <vector>

extern "C" void cs_skin(CpuGroups* groups, void* entry_parameters, void* globals);

// `vertices`: PackedVertices::words. `ways`: three floats per undeformed vertex.
inline void skin_on_cpu(std::span<const SkinJob> jobs, const std::vector<uint32_t>& rest, const std::vector<JointMatrix>& joints,
                        std::vector<uint32_t>& vertices, std::vector<glm::vec3>& ways, bool fresh, uint32_t mistake = 0)
{
    const auto address = [](const auto& items) { return reinterpret_cast<uint64_t>(items.data()); };
    ways.resize(rest.size() / kRestWords);
    for (const SkinJob& job : jobs) {
        const SkinPush push = {address(rest), address(joints), address(vertices), address(ways), job, fresh ? 1u : 0u, mistake, 0};
        const SkinPush* globals = &push;
        CpuGroups groups = {{0, 0, 0}, {(job.count + kSkinGroup - 1) / kSkinGroup, 1, 1}};
        cs_skin(&groups, nullptr, &globals);
    }
}
