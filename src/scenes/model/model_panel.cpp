#include "scenes/model/model_panel.h"

#include "base/lamp_script.h"
#include "scenes/model/model_settings.h"

#include <imgui.h>

#include <algorithm>
#include <string>
#include <type_traits>
#include <vector>

namespace {

// How far a slider goes stands in the table of settings, beside what --set takes.
class Sliders {
public:
    explicit Sliders(ModelSettings& settings) : table_(model_settings(settings)) {}
    // Without a format whole numbers are shown as they are.
    template <typename T>
    void operator()(T& setting, const char* label, const char* format = nullptr, ImGuiSliderFlags flags = 0) const
    {
        const auto row = std::ranges::find(table_, decltype(ModelSetting::value)(&setting), &ModelSetting::value);
        if (row == table_.end()) return ImGui::Text("%s: not in the table", label);     // for the test model_panel
        const Limits& limits = row->slider.least == -kNoLimit ? row->limits : row->slider;
        const T least = static_cast<T>(limits.least), most = static_cast<T>(limits.most);
        constexpr ImGuiDataType type = std::is_same_v<T, float> ? ImGuiDataType_Float : std::is_same_v<T, int> ? ImGuiDataType_S32 : ImGuiDataType_U32;
        ImGui::SliderScalar(label, type, &setting, &least, &most, format, flags | ImGuiSliderFlags_AlwaysClamp);
    }

private:
    std::vector<ModelSetting> table_;
};

// book-begin: fast-panel
void fast_part(ModelSettings& s, const PanelFacts& facts)
{
    const FastBuilt& built = facts.fast_built;
    const uint32_t here = fast_switches(s.renderer == 2, built), on = s.fast_paths(facts.fast_by_itself, built) & here;
    const uint32_t all = here & (s.renderer == 2 ? kFastRealtime : kFast) & built.worth_it;
    if (s.renderer == 1) ImGui::Text("shown: %s", on == 0 ? "the reference" : "a faster way to the same light");
    uint32_t box = on;
    if (ImGui::CheckboxFlags("fast", &box, all)) s.fast = {.all = (box & all) != 0};   // and no exceptions
    ImGui::Indent();
    for (const FastSwitch& f : kFastSwitches) {
        if (!(here & f.feature)) continue;
        bool checked = (on & f.feature) != 0;
        if (ImGui::Checkbox(f.label, &checked)) fast_set(s.fast, f.setting, checked ? 1.0f : 0.0f);
    }
    ImGui::TextDisabled("opacity micromaps: %s", facts.micromaps ? "built" : "none");
    ImGui::Unindent();
}
// book-end: fast-panel

void lamps_part(ModelSettings& s, const PanelFacts& facts, const Sliders& slider)
{
    if (!facts.lamps) return;
    ImGui::Checkbox("choose lamps on purpose", &s.choose_lights);
    ImGui::BeginDisabled(!s.choose_lights);
    if (s.path_tracing()) {
        slider(s.light_candidates, "candidates");
    } else {
        slider(s.realtime.light_candidates, "candidates");
        slider(s.realtime.later_candidates, "candidates of later surfaces");
    }
    if (bool on = s.by_region(); facts.lamp_regions && ImGui::Checkbox("close lamps first", &on)) s.light_regions = on;
    ImGui::EndDisabled();
}

void reference_part(ModelSettings& s, const PanelFacts& facts, const Sliders& slider)
{
    ImGui::Text("%u samples per pixel, %llu dropped", facts.samples, static_cast<unsigned long long>(facts.dropped));
    slider(s.bounces, "bounces");
    slider(s.samples_per_frame, "samples per frame");
    slider(s.samples, "samples", s.samples == 0 ? "no end" : "%d", ImGuiSliderFlags_Logarithmic);
    slider(s.most_light, "limit of a path's light", s.most_light > 0.0f ? "%.1f (darkens)" : "none");
    lamps_part(s, facts, slider);
    fast_part(s, facts);
}

void drawing_part(ModelSettings& s, const PanelFacts& facts)
{
    if (bool rays = s.by_view_rays(facts.much_to_draw); ImGui::Checkbox("find the surfaces by view rays", &rays)) s.view_rays = rays;
    if (s.by_view_rays(facts.much_to_draw)) return;
    ImGui::Text("%u of %zu objects drawn", facts.drawn, facts.objects);
    ImGui::Checkbox("skip objects out of view", &s.culling);
    ImGui::Checkbox("draw depth first", &s.depth_first);
}

void realtime_part(ModelSettings& s, const PanelFacts& facts, const Sliders& slider)
{
    const auto stage = [&](const char* name, uint32_t bit) { ImGui::CheckboxFlags(name, &s.denoiser.stages, bit); };
    slider(s.realtime.bounces, "surfaces per path");
    ImGui::Checkbox("sky ray", &s.realtime.sky_ray);
    ImGui::Checkbox("look through mirrors", &s.realtime.mirrors);
    ImGui::Checkbox("sky rays from later surfaces", &s.realtime.later_sky_rays);
    if (facts.travels) ImGui::Checkbox("shadows of moving things apart", &s.moving_shadows);
    slider(s.shine_spread, "small round mirrors", s.shine_spread > 0.0f ? "spread by %.2f pixels" : "as painted");
    lamps_part(s, facts, slider);
    fast_part(s, facts);
    ImGui::Checkbox("denoise", &s.denoise);
    if (!s.denoise) return;
    slider(s.denoiser.most_frames, "frames in the mean");
    slider(s.denoiser.passes, "filter passes");
    slider(s.denoiser.difference, "difference allowed", "%.1f");
    stage("filter neighbours", kFilterNeighbours);
    stage("repair short histories", kRepairShort);
    stage("replace old light", kAntiLag);
    stage("follow mirrored things", kMirrorMotion);
}

void torch_part(ModelSettings& s)
{
    bool on = s.torch > 0;
    if (ImGui::Checkbox("torch (L)", &on)) s.torch = on ? kTorchLight : 0.0f;
    if (s.upscaler == 3) ImGui::Checkbox("light of torches past the denoiser", &s.lamps_apart);
}

std::optional<double> clock_part(ModelSettings& s, const PanelFacts& facts, const Sliders& slider)
{
    slider(s.speed, "speed of moving things", "%.2f");
    float now = facts.clock;
    const bool moved = ImGui::SliderFloat("clock", &now, 0.0f, facts.clip, "%.2f s");
    if (facts.faces) ImGui::Checkbox("people look at you", &s.glances);
    if (facts.people) ImGui::Checkbox("people go round you", &s.make_way);
    if (!moved) return {};
    s.hold = -1.0f;         // to a moment, and stay there
    s.speed = 0.0f;
    return now;
}

void lens_part(ModelSettings& s, const PanelFacts& facts, const Sliders& slider)
{
    slider(s.exposure, "exposure", "%.1f stops");
    ImGui::Checkbox("automatic exposure", &s.auto_exposure);
    if (s.auto_exposure) {
        ImGui::SameLine();
        ImGui::Text("%+.1f stops", static_cast<double>(facts.eye_stops));
        slider(s.metering.strength, "lightens the dark", "%.2f");
    }
    slider(s.bloom.share, "bloom", s.bloom.share > 0.0f ? "%.3f of all light" : "off");
    if (s.bloom.share > 0.0f) slider(s.bloom.width, "bloom width", "%.2f");
    // The slider is a limit as long as the sun decides, and says so.
    slider(s.local_tone.strength, "areas alike", s.local_tone.strength <= 0.0f ? "off" : s.tone_by_sun ? "at most %.2f" : "%.2f");
    if (s.local_tone.strength > 0.0f) {
        ImGui::Checkbox("as the sun asks", &s.tone_by_sun);
        ImGui::SameLine();
        ImGui::Text("now %.2f", static_cast<double>(facts.areas_now));
    }
    slider(s.metering.white, "white balance", s.metering.white > 0.0f ? "%.2f of the way" : "off");
    ImGui::Combo("tone mapper", &s.tonemapper, "neutral\0ACES\0none\0warm\0Gran Turismo 7\0");
}

void upscaler_part(ModelSettings& s, const PanelFacts& facts, const Sliders& slider)
{
    ImGui::Combo("upscaler", &s.upscaler, "none\0our own\0DLSS\0DLSS Ray Reconstruction\0");
    if (s.upscaler == 0) return;
    const bool nvidia = (s.upscaler == 3 && !facts.no_reconstruction) || (s.upscaler >= 2 && !facts.no_dlss);
    if (nvidia) {
        ImGui::BeginDisabled(s.render_lines > 0);
        ImGui::Combo("quality", &s.quality, "DLAA\0quality\0balanced\0performance\0ultra performance\0");
        ImGui::EndDisabled();
        // No slider: each new size sets the network up anew.
        if (ImGui::BeginCombo("lines rendered", s.render_lines > 0 ? std::to_string(s.render_lines).c_str() : "by quality")) {
            for (const uint32_t lines : {0u, 480u, 540u, 600u, 720u, 1080u}) {
                if (ImGui::Selectable(lines > 0 ? std::to_string(lines).c_str() : "by quality", lines == s.render_lines)) s.render_lines = lines;
            }
            ImGui::EndCombo();
        }
    } else {
        slider(s.scale, "render scale", "%.2f");
    }
    if (s.upscaler == 3 && facts.no_reconstruction) ImGui::TextUnformatted("no Ray Reconstruction here (see the log)");
    else if (s.upscaler == 3) ImGui::Combo("it is told of mirrors", &s.reflections, "nothing\0how far away things are\0to look through them\0");
    if (s.upscaler >= 2 && facts.no_dlss) ImGui::TextUnformatted("no DLSS here (see the log): our own instead");
    ImGui::Text("rendered at %u x %u", facts.width, facts.height);
}

void day_part(ModelSettings& s, const PanelFacts& facts, const Sliders& slider)
{
    if (bool on = s.time_of_day >= 0.0f; ImGui::Checkbox("time of day", &on)) s.time_of_day = on ? 12.0f : -1.0f, s.day_hours = 0.0;
    if (s.time_of_day < 0.0f) return;
    if (float hours = s.hour(); ImGui::SliderFloat("hours", &hours, 0.0f, 23.99f, "%.2f", ImGuiSliderFlags_AlwaysClamp)) s.time_of_day = hours, s.day_hours = 0.0;
    slider(s.day_speed, "times faster than real", "%.0f", ImGuiSliderFlags_Logarithmic);
    slider(s.day.latitude, "latitude", "%.0f deg");
    slider(s.day.day, "day of the year", "%.0f");
    slider(s.day.north, "north", "%.0f deg");
    slider(s.day.haze, "haze", "%.2f");
    ImGui::Checkbox("air before far things", &s.air);
    ImGui::Checkbox("shadows of clouds", &s.cloud_shadows);
    slider(s.clouds.wind, "wind up there", "%.0f m/s");
    slider(s.clouds.height, "height of the clouds", "%.1f km");
    ImGui::Text("sun %.1f degrees high, exposure %+.1f stops", static_cast<double>(facts.sun_height), static_cast<double>(facts.hour_stops));
}

// Each change makes the picture of the sky anew.
void night_part(ModelSettings& s, const Sliders& slider)
{
    slider(s.night_sky.clouds, "clouds", "%.2f");
    slider(s.night_sky.city, "city glow", "%.2f");
    slider(s.night_sky.city_azimuth, "city azimuth", "%.0f deg");
    slider(s.night_sky.stars, "stars", "%.2f");
    slider(s.moon, "moon (where the sun is)", "%.2f");
}

void weather_part(ModelSettings& s, const PanelFacts& facts, const Sliders& slider)
{
    if (facts.can_rain) {
        slider(s.rain, "rain", s.rain > 0.0f ? "%.2f" : "off");
        if (float wet = s.wetness(); ImGui::SliderFloat("wet", &wet, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp)) s.wet = wet;
    }
    if (facts.old) slider(s.age, "wear", "%.2f");
    if (facts.steam) slider(s.steam.amount, "steam", s.steam.amount > 0.0f ? "%.2f" : "off");
    if (facts.fire) ImGui::Checkbox("fire and sparks", &s.particles);
    if (facts.gusts) ImGui::Checkbox("wind", &s.wind);
    if (facts.pool) ImGui::Checkbox("waves", &s.waves);
    slider(s.fog.density, "fog", s.fog.density > 0.0f ? "%.3f per metre" : "off", ImGuiSliderFlags_Logarithmic);
    if (s.fog.density <= 0.0f) return;
    slider(s.fog.height, "fog height", "%.1f m", ImGuiSliderFlags_Logarithmic);
    slider(s.fog.forward, "fog glows towards light", "%.2f");
}

}   // namespace

std::optional<double> model_panel(ModelSettings& s, const PanelFacts& facts)
{
    const Sliders slider(s);
    std::optional<double> moment;
    ImGui::Combo("renderer", &s.renderer, "G-buffer\0path tracer (reference)\0real-time paths\0");
    if (s.renderer != 0 && !facts.too_large.empty()) ImGui::TextWrapped("too large a picture: %s", facts.too_large.c_str());
    if (s.path_tracing()) reference_part(s, facts, slider);
    else drawing_part(s, facts);
    if (s.realtime_paths()) realtime_part(s, facts, slider);
    torch_part(s);
    if (facts.moves) moment = clock_part(s, facts, slider);
    lens_part(s, facts, slider);
    ImGui::Combo("view", &s.view, "lit\0base colour\0normals\0roughness\0metalness\0occlusion\0geometric normals\0sun visibility\0rays against raster\0"
                 "paths: diffuse\0paths: specular\0paths: sun\0filtered: diffuse\0filtered: specular\0filtered: sun\0"
                 "frames in the mean\0remaining noise\0distance to what is mirrored\0left by moving things\0");
    upscaler_part(s, facts, slider);

    if (!facts.photograph) day_part(s, facts, slider);
    const bool in_day = s.time_of_day >= 0.0f && !facts.photograph;
    if (!facts.photograph) ImGui::Checkbox("space", &s.space);
    if (s.space && !facts.photograph) slider(s.planet_degrees, "planet size", "%.0f deg"), slider(s.planet_azimuth, "planet azimuth", "%.0f deg"), slider(s.planet_elevation, "planet elevation", "%.0f deg");
    if (!facts.photograph && !in_day) ImGui::Checkbox("night", &s.night);
    if (facts.night || in_day) night_part(s, slider);
    slider(s.sun_azimuth, "sun azimuth", "%.0f deg");
    slider(s.sun_elevation, "sun elevation", "%.0f deg");
    if (!facts.night) slider(s.sun_strength, "sun strength", "%.1f");
    weather_part(s, facts, slider);
    slider(s.sun_size, "sun size", "%.2f deg");
    slider(s.sky, "sky strength", "%.2f");
    if (!s.path_tracing()) slider(s.shadow_rays, "shadow rays");
    return moment;
}
