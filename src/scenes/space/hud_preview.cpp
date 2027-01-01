// The displays as pictures, without the game and without a graphics card, in less than a second: for whoever works on them, and for the tests that ask whether anything lies over anything else.
//
//   hud_preview <screen> <look 0..2> <out.png> [size 2560x1440] [plain|long|empty] [behind=<picture>] [holo=<folder of pictures>]
//
// What is said on a screen is made up here (facts_of), in the words of the game; `long`: with the longest names that come, `empty`: with nothing in a list. kit: every part of pen_kit.cpp once.
#include "base/image_io.h"
#include "base/ui_on_cpu.h"
#include "scenes/space/hud_samples.h"
#include "scenes/space/look.h"
#include "scenes/space/pen.h"

#include <cctype>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace {

// Holograms out of a folder, as docs/superpowers/research/ui-2027-01-01/drafts/holo.py writes them: <name>.png, ships as <kind>_behind.png.
struct Folder final : HoloSource {
    std::filesystem::path folder;
    UiOnCpu& ui;
    std::map<std::string, CpuPicture> read;
    Folder(std::filesystem::path f, UiOnCpu& u) : folder(std::move(f)), ui(u) {}
    HoloPicture get(const std::string& name)
    {
        const auto [it, is_new] = read.try_emplace(name);
        if (is_new) {
            uint32_t w = 0, h = 0;
            if (const auto file = folder / (name + ".png"); std::filesystem::exists(file) && read_image(file, w, h, it->second.rgba)) it->second.width = static_cast<int>(w), it->second.height = static_cast<int>(h);
            else it->second.rgba.clear();
            // White on black, without alpha: how bright it is is how much of it there is.
            std::vector<uint8_t>& p = it->second.rgba;
            bool solid = true;
            for (size_t i = 3; i < p.size() && solid; i += 4) solid = p[i] == 255;
            if (solid) for (size_t i = 0; i < p.size(); i += 4) p[i + 3] = p[i], p[i] = p[i + 1] = p[i + 2] = 255;
        }
        if (it->second.empty()) return {};
        const ImTextureID id = 1000 + static_cast<ImTextureID>(std::distance(read.begin(), it)) * 7 + std::hash<std::string>{}(name) % 100000 * 1000;
        ui.pictures[id] = &it->second;
        return {id};
    }
    HoloPicture ship(ShipKind kind, int, const glm::mat3&) override { return get(kind == ShipKind::Harrier ? "harrier_behind" : kind == ShipKind::Lancer ? "lancer_behind" : "skua_ahead"); }
    // By the names of the game: "Scatter gun" is arm_scatter.png, "Torpedoes" arm_torpedo.png.
    HoloPicture picture(HoloThing thing, std::string_view name) override
    {
        constexpr const char* kKinds[] = {"ship_", "weapon_", "ware_", "place_"};                 // by HoloThing
        std::string low(name);
        for (char& c : low) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c == ' ' ? '_' : c;
        const std::string first = low.substr(0, low.find('_'));
        for (const std::string& file : {kKinds[static_cast<size_t>(thing)] + low, "arm_" + low, low, "arm_" + first, "arm_" + first.substr(0, first.ends_with("es") ? first.size() - 2 : first.size()), first + "_ahead", first})
            if (const HoloPicture p = get(file)) return p;
        return {};
    }
};

}   // namespace

int main(int many, char** args)
{
    const std::vector<std::string> a(args + 1, args + many);
    if (a.size() < 3) return std::puts("hud_preview <screen> <look 0..2> <out.png> [size] [plain|long|empty] [behind=<picture>] [holo=<folder>]\nscreens:"), [] { for (const std::string& s : hud_sample_names()) std::printf("  %s\n", s.c_str()); }(), 2;
    glm::ivec2 size = {2560, 1440};
    HudSample how = HudSample::Plain;
    std::filesystem::path behind, holo;
    for (size_t i = 3; i < a.size(); ++i) {
        int w = 0, h = 0;
        if (a[i].starts_with("behind=")) behind = a[i].substr(7);
        else if (a[i].starts_with("holo=")) holo = a[i].substr(5);
        else if (a[i] == "long") how = HudSample::Long;
        else if (a[i] == "empty") how = HudSample::Empty;
        else if (std::sscanf(a[i].c_str(), "%dx%d", &w, &h) == 2 && w >= 320 && h >= 200 && w <= 7680 && h <= 4320) size = {w, h};
    }
    look_use(static_cast<LookKind>(std::stoi(a[1]) % static_cast<int>(LookKind::kCount)));

    CpuPicture picture{size.x, size.y, std::vector<uint8_t>(static_cast<size_t>(size.x) * size.y * 4, 255)};
    for (size_t i = 0; i < picture.rgba.size(); i += 4) picture.rgba[i] = 18, picture.rgba[i + 1] = 20, picture.rgba[i + 2] = 24;
    if (uint32_t w = 0, h = 0; !behind.empty()) {
        std::vector<uint8_t> from;
        if (!read_image(behind, w, h, from)) return 1;
        for (int y = 0; y < size.y; ++y) for (int x = 0; x < size.x; ++x)
            for (int k = 0; k < 3; ++k) picture.rgba[(static_cast<size_t>(y) * size.x + x) * 4 + k] = from[(static_cast<size_t>(y * static_cast<int>(h) / size.y) * w + x * static_cast<int>(w) / size.x) * 4 + k];
    }
    const CpuPicture soft = out_of_focus(picture, 34.0f * static_cast<float>(size.y) / 1440);

    ui_on_cpu_begin(glm::vec2(size), std::filesystem::path(args[0]).parent_path() / "fonts");
    UiOnCpu ui;
    ui.pictures[1000] = &soft, ui.glow = look().glow;
    Folder pictures(holo, ui);
    for (int frame = 0; frame < 2; ++frame) {                    // letters of a size that is new come with the second one
        ImGui::NewFrame();
        hud_sample_draw(a[0], how, *ImGui::GetBackgroundDrawList(), glm::vec2(size), 1000, holo.empty() ? nullptr : &pictures);
        ImGui::Render();
        if (frame == 1) ui_on_cpu_draw(ui, picture);
        else { CpuPicture none{1, 1, {0, 0, 0, 255}}; ui_on_cpu_draw(ui, none); }
    }
    ImGui::DestroyContext();
    return write_png(a[2], static_cast<uint32_t>(size.x), static_cast<uint32_t>(size.y), picture.rgba.data()) ? 0 : 1;
}
