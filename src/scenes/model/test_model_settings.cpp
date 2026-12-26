// What every name for --set does with a value, also with one that makes no sense: compared with a list
// that was written down before (settings_recorded.txt). Plain executable: returns the failure count.
//   test_model_settings <settings_recorded.txt>
//   test_model_settings record              prints such a list
#include "scenes/model/model_settings.h"

#include <cstdio>
#include <cstring>
#include <format>
#include <fstream>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

static int g_failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

// The list without its headings.
static std::vector<ModelSetting> settings_of(ModelSettings& s)
{
    std::vector<ModelSetting> all = model_settings(s);
    std::erase_if(all, [](const ModelSetting& setting) { return setting.name.empty(); });
    return all;
}

static std::string text(const ModelSetting& setting)
{
    return std::visit([]<typename Pointer>(Pointer v) -> std::string {
        if constexpr (std::is_same_v<Pointer, std::monostate>) return "nowhere";
        else if constexpr (std::is_same_v<Pointer, std::optional<bool>*>) return !*v ? "-" : **v ? "yes" : "no";
        else if constexpr (std::is_same_v<Pointer, bool*>) return *v ? "yes" : "no";
        else if constexpr (std::is_same_v<Pointer, ShareTriangles*>) return std::to_string(static_cast<int>(*v));
        else return std::format("{}", *v);
    }, setting.value);
}

constexpr float kInfinite = std::numeric_limits<float>::infinity(), kNoNumber = std::numeric_limits<float>::quiet_NaN();
constexpr float kGiven[] = {kNoNumber, -kInfinite, -1e10f, -2.5f, -0.5f, 0.0f, 0.3f, 1.0f, 1.7f, 2.5f, 7.0f, 30.0f, 300.0f, 2000.0f, 1e6f, 1e10f, kInfinite};

// One line of the list: what the setting is after each of kGiven.
static std::string line_of(const ModelSetting& setting, size_t number)
{
    std::string line = std::format("{:<20}", setting.name);
    for (const float given : kGiven) {
        ModelSettings s;
        const std::vector<ModelSetting> all = settings_of(s);
        std::vector<std::string> before;
        for (const ModelSetting& other : all) before.push_back(text(other));
        if (!model_setting_set(s, setting.name, given)) {
            std::printf("FAIL there is no %s\n", std::string(setting.name).c_str());
            ++g_failures;
        }
        line += std::format(" {:>8}", text(all[number]));
        for (size_t i = 0; i < all.size(); ++i) {
            if (i == number || text(all[i]) == before[i]) continue;
            std::printf("FAIL %s=%g changes %s as well\n", std::string(setting.name).c_str(), static_cast<double>(given), std::string(all[i].name).c_str());
            ++g_failures;
        }
    }
    return line;
}

static void record()
{
    std::printf("%-20s", "# given");
    for (const float given : kGiven) std::printf(" %8s", std::format("{}", given).c_str());
    std::printf("\n");
    ModelSettings s;
    const std::vector<ModelSetting> all = settings_of(s);
    for (size_t i = 0; i < all.size(); ++i) std::printf("%s\n", line_of(all[i], i).c_str());
}

// Everything in the list still does the same. Names that are not in it are new.
static void does_what_it_did(const char* path)
{
    std::map<std::string, std::string> recorded;
    std::ifstream file(path);
    for (std::string line; std::getline(file, line);) {
        if (!line.empty() && line[0] != '#') recorded[line.substr(0, line.find(' '))] = line;
    }
    CHECK(recorded.size() > 100);
    ModelSettings s;
    const std::vector<ModelSetting> all = settings_of(s);
    for (size_t i = 0; i < all.size(); ++i) {
        const auto found = recorded.find(std::string(all[i].name));
        if (found == recorded.end()) continue;
        if (const std::string now = line_of(all[i], i); now != found->second) {
            std::printf("FAIL not as it was:\n  was %s\n  now %s\n", found->second.c_str(), now.c_str());
            ++g_failures;
        }
        recorded.erase(found);
    }
    for (const auto& [name, line] : recorded) {
        std::printf("FAIL there is no %s any more\n", name.c_str());
        ++g_failures;
    }
}

// Of two with one name the second could never be set, and nothing would say so: that is how the wind of the clouds and the gusts in the
// lane met in one merge, without a conflict.
static void each_name_has_one_meaning()
{
    std::set<std::string_view> names = {"fast"};
    for (const FastSwitch& part : kFastSwitches) names.insert(part.setting);
    ModelSettings s;
    std::set<decltype(ModelSetting::value)> places;
    for (const ModelSetting& setting : settings_of(s)) {
        if (names.insert(setting.name).second && places.insert(setting.value).second) continue;
        std::printf("FAIL %s: its name, or the place where it is kept, is taken already\n", std::string(setting.name).c_str());
        ++g_failures;
    }
}

// What they are at first lies between their limits, the panel offers nothing that --set refuses, and --help knows them all.
static void the_list_is_sound()
{
    ModelSettings s;
    const std::string help = model_settings_help();
    for (const ModelSetting& setting : settings_of(s)) {
        const std::string name(setting.name);
        const Limits& limits = setting.limits;
        bool ok = limits.least < limits.most && (!limits.below || *limits.below < limits.least);
        ok = ok && setting.slider.least < setting.slider.most && (setting.slider.least == -kNoLimit || (setting.slider.least >= limits.least && setting.slider.most <= limits.most));
        std::visit([&]<typename Pointer>(Pointer value) {
            if constexpr (std::is_same_v<Pointer, float*> || std::is_same_v<Pointer, int*> || std::is_same_v<Pointer, uint32_t*>) {
                const auto at_first = static_cast<float>(*value);
                if (setting.name != "animation") ok = ok && ((at_first >= limits.least && at_first <= limits.most) || at_first == limits.below);
            }
        }, setting.value);
        ok = ok && help.find("\n  " + name + " ") != std::string::npos;
        if (ok) continue;
        std::printf("FAIL the line of %s in the list\n", name.c_str());
        ++g_failures;
    }
}

static void odd_ones()
{
    ModelSettings s;
    CHECK(!model_setting_set(s, "no-such-setting", 1.0f));
    CHECK(!model_setting_set(s, "", 1.0f));
    // The parts of `fast` stand in a table of their own.
    CHECK(model_setting_set(s, "fast", 1.0f) && s.fast.all == true);
    CHECK(model_setting_set(s, "fast_cones", 0.0f) && s.fast.off == kTextureCones && s.fast.on == 0);
    CHECK(model_setting_set(s, "fast_cones", 1.0f) && s.fast.on == kTextureCones && s.fast.off == 0);
    // Of a number of lines and a mode the later one counts.
    CHECK(model_setting_set(s, "render_lines", 540.0f) && s.render_lines == 540 && model_setting_set(s, "quality", 1.0f) && s.render_lines == 0 && s.quality == 1);
    // The hour wraps around, and a day that has run begins again.
    s.day_hours = 3.0;
    CHECK(model_setting_set(s, "day_speed", 60.0f) && s.day_hours == 3.0);
    CHECK(model_setting_set(s, "time_of_day", 25.5f) && s.time_of_day == 1.5f && s.day_hours == 0.0);
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: test_model_settings <settings_recorded.txt>|record\n");
        return 2;
    }
    if (std::strcmp(argv[1], "record") == 0) {
        record();
        return g_failures;
    }
    each_name_has_one_meaning();
    the_list_is_sound();
    does_what_it_did(argv[1]);
    odd_ones();
    if (g_failures == 0) std::printf("all checks passed\n");
    return g_failures;
}
