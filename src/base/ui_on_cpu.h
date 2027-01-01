// What ImGui has drawn, as a picture, without a graphics card: for previews of the displays and for tests of them. Slow and simple; it shall look like the card's within a few steps of 255.
#pragma once

#include <imgui.h>

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <vector>

struct CpuPicture {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
    bool empty() const { return rgba.empty(); }
};
struct UiOnCpu {
    std::map<ImTextureID, const CpuPicture*> pictures;      // what AddImage may be given, by number; from 1000 on, lower ones are ImGui's own
    float glow = 0;                                         // as UiLight::glow
};
// A context of ImGui's that needs no backend, with the typefaces in `fonts`. One at a time; end it with ImGui::DestroyContext().
void ui_on_cpu_begin(glm::vec2 size, const std::filesystem::path& fonts);
// After ImGui::Render(): lays everything over `picture`.
void ui_on_cpu_draw(const UiOnCpu& ui, CpuPicture& picture);
CpuPicture out_of_focus(const CpuPicture& picture, float radius);      // as ui_backdrop(); radius: pixels
