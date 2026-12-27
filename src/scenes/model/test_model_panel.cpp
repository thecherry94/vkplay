// The panel of the model scene without a window: Dear ImGui writes down as text what it would draw. Plain executable: returns the failure count.
#include "scenes/model/model_panel.h"
#include "scenes/model/model_settings.h"

#include <imgui.h>

#include <cstdio>
#include <format>
#include <string>

static int g_failures = 0;

static void expect(bool ok, const char* what, const std::string& where)
{
    if (ok) return;
    std::printf("FAIL %s (%s)\n", what, where.c_str());
    ++g_failures;
}

static std::string shown(ModelSettings& settings, const PanelFacts& facts)
{
    ImGui::NewFrame();
    ImGui::Begin("panel");
    ImGui::LogToClipboard();
    model_panel(settings, facts);
    ImGui::LogFinish();
    ImGui::End();
    ImGui::EndFrame();
    const char* text = ImGui::GetClipboardText();
    return text ? text : "";
}

int main()
{
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {800, 4000};
    unsigned char* pixels = nullptr;
    int width = 0, height = 0;
    io.Fonts->GetTexDataAsAlpha8(&pixels, &width, &height);     // nobody else makes them here

    // A scene that has everything, and one that has nothing.
    for (const bool all : {false, true}) {
        const PanelFacts facts = {.much_to_draw = false, .moves = all, .travels = all, .clip = 2, .lamps = all, .lamp_regions = all, .night = all,
                                  .areas_now = 0.16f, .can_rain = all, .steam = all, .fire = all, .gusts = all, .pool = all};
        for (int renderer = 0; renderer < 3; ++renderer) {
            for (int upscaler = 0; upscaler < 4; ++upscaler) {
                for (const float hour : {-1.0f, 17.25f}) {
                    ModelSettings settings = {.renderer = renderer, .auto_exposure = true, .upscaler = upscaler, .time_of_day = hour};
                    settings.bloom.share = settings.fog.density = 0.05f;
                    settings.local_tone.strength = 0.4f;
                    settings.tone_by_sun = upscaler % 2 == 0;
                    const std::string text = shown(settings, facts), where = std::format("renderer {}, upscaler {}, hour {}, {}", renderer, upscaler, hour, all ? "all" : "nothing");
                    const auto has = [&](const char* word) { return text.find(word) != std::string::npos; };
                    expect(!has("not in the table"), "a slider without limits", where);
                    expect(has("exposure") && has("fog height") && has("bloom width") && has("areas alike") && has("white balance"), "what is always of use is there", where);
                    expect(has("at most 0.40") == settings.tone_by_sun && has("0.40") && has("now 0.16"), "the slider says whether it is a limit, and what holds now", where);
                    expect(has("surfaces per path") == (renderer == 2) && has("small round mirrors") == (renderer == 2) && has("bounces") == (renderer == 1) && has("draw depth first") == (renderer != 1), "each renderer has its own", where);
                    expect(has("choose lamps on purpose") == (all && renderer != 0) && has("fire and sparks") == all && has("clock") == all && has("waves") == all,
                           "only what the scene has", where);
                    expect(has("17.25") == (hour > 0) && has("latitude") == (hour > 0), "the hour", where);
                    expect(has("lines rendered") == (upscaler >= 2) && has("quality") == (upscaler >= 2) && has("render scale") == (upscaler == 1), "the upscaler's own", where);
                    expect(settings.renderer == renderer && settings.hour() == ModelSettings{.time_of_day = hour}.hour() && settings.wet < 0, "looking changes nothing", where);
                }
            }
        }
    }
    ImGui::DestroyContext();
    if (g_failures == 0) std::printf("all checks passed\n");
    return g_failures;
}
