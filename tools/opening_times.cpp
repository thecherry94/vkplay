// What opening a scene costs the processor, step by step, and a checksum of what each step
// makes: a faster way must have the same. No GPU, and no texture is taken from the cache.
//   opening_times <file> [--copies <n>] [--repeat <n>] [--textures]
//   opening_times <file> --copies <n> --at-most <x>     fails if the rain takes more than x times as long among n copies as
//                                                       for one: that is what grows when something is done for each object in turn
#include "base/accel_plan.h"
#include "base/ages.h"
#include "base/compact_triangles.h"
#include "base/drips.h"
#include "base/light_list.h"
#include "base/model.h"
#include "base/model_copies.h"
#include "base/rain_map.h"
#include "base/texture_cache.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

// Of each step the times of all rounds and the checksum, which has to be the same in every round.
struct Step {
    std::vector<double> ms;
    uint64_t sum = 0;
    bool steady = true;
};
std::vector<std::string> g_order;
std::map<std::string, Step> g_steps;

template <typename T>
uint64_t sum_of(const std::vector<T>& items, uint64_t seed = 0)
{
    return hash_bytes({reinterpret_cast<const uint8_t*>(items.data()), items.size() * sizeof(T)}, seed);
}

// `work` does it, `sum` looks at what came out and is not timed.
void step(const std::string& name, const auto& work, const auto& sum)
{
    const auto start = std::chrono::steady_clock::now();
    work();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    if (!g_steps.contains(name)) g_order.push_back(name);
    Step& s = g_steps[name];
    const uint64_t now = sum();
    s.steady = s.steady && (s.ms.empty() || s.sum == now);
    s.sum = now;
    s.ms.push_back(ms);
}

bool open(const std::string& file, uint32_t copies, bool textures)
{
    ModelData data;
    bool ok = true;
    step("file", [&] { ok = model_load(file, data, {.bake = textures}); }, [&] {
        uint64_t sum = sum_of(data.indices, sum_of(data.vertices));
        for (const TextureData& t : data.textures) sum = sum_of(t.baked.bytes, sum);
        return sum;
    });
    if (!ok || !model_copies(data, copies)) return false;
    RainMap map;
    std::vector<Drip> drips;
    AgesFound ages;
    LightListData lamps;
    LightRegionsData regions;
    CompactTriangles triangles;
    AccelPlan plan;
    std::vector<ModelDraw> draws;
    step("rain map", [&] { map = rain_map_build(data); }, [&] { return sum_of(map.squares); });
    step("drips", [&] { drips = drips_find(data, map); }, [&] { return sum_of(drips); });
    step("ages", [&] { ages = ages_find(data); }, [&] { return sum_of(ages.members, sum_of(ages.cells, sum_of(ages.marks, sum_of(ages.ground, sum_of(ages.things))))); });
    step("lamps", [&] { lamps = light_list_build(data); }, [&] { return sum_of(lamps.table, sum_of(lamps.lights)); });
    step("lamps checked", [&] { ok = light_list_problem(data, lamps).empty(); }, [&] { return uint64_t{ok}; });
    step("lamp regions", [&] { regions = light_regions_build(lamps, data); }, [&] { return sum_of(regions.slots, sum_of(regions.members)); });
    step("lamp regions checked", [&] { ok = light_regions_problem(lamps, regions).empty(); }, [&] { return uint64_t{ok}; });
    step("triangles", [&] { ok = compact_triangles(data, triangles); }, [&] { return sum_of(triangles.first, sum_of(triangles.triangles)); });
    step("draws", [&] { draws = model_draws(data); }, [&] { return uint64_t{draws.size()}; });
    step("plan of structures", [&] { ok = accel_plan(data, plan); }, [&] { return sum_of(plan.baked); });
    return ok;
}

// The quickest of three, for all that has to do with rain.
double rain_ms(const std::string& file, uint32_t copies)
{
    g_steps.clear();
    for (int i = 0; i < 3; ++i) {
        if (!open(file, copies, false)) return -1;
    }
    return std::ranges::min(g_steps["rain map"].ms) + std::ranges::min(g_steps["drips"].ms);
}

}   // namespace

int main(int argc, char** argv)
{
    uint32_t copies = 1, repeat = 1, at_most = 0;
    bool textures = false;
    std::string file;
    for (int i = 1; i < argc; ++i) {
        const auto number = [&] { return static_cast<uint32_t>(std::max(1, i + 1 < argc ? std::atoi(argv[++i]) : 1)); };
        if (std::strcmp(argv[i], "--copies") == 0) copies = number();
        else if (std::strcmp(argv[i], "--repeat") == 0) repeat = number();
        else if (std::strcmp(argv[i], "--at-most") == 0) at_most = number();
        else if (std::strcmp(argv[i], "--textures") == 0) textures = true;
        else file = argv[i];
    }
    if (file.empty()) {
        std::printf("usage: opening_times <file> [--copies <n>] [--repeat <n>] [--textures] [--at-most <x>]\n");
        return 2;
    }
    if (at_most > 0) {
        const double one = rain_ms(file, 1), many = rain_ms(file, copies);
        std::printf("rain map and drips: %.0f ms, among %u copies %.0f ms, %.1f times as long\n", one, copies, many, many / one);
        return one > 0 && many > 0 && many <= at_most * one ? 0 : 1;
    }
    for (uint32_t i = 0; i < repeat; ++i) {
        if (!open(file, copies, textures)) return 1;
    }
    std::printf("%-22s %9s %9s %9s   checksum\n", "ms", "median", "fastest", "slowest");
    bool steady = true;
    for (const std::string& name : g_order) {
        Step& s = g_steps[name];
        std::sort(s.ms.begin(), s.ms.end());
        std::printf("%-22s %9.1f %9.1f %9.1f   %016llx%s\n", name.c_str(), s.ms[s.ms.size() / 2], s.ms.front(), s.ms.back(), static_cast<unsigned long long>(s.sum),
                    s.steady ? "" : "  CHANGES FROM ROUND TO ROUND");
        steady = steady && s.steady;
    }
    return steady ? 0 : 1;
}
