// The radiance cache's table by itself (shaders/radiance_cache.slang), and
// what the CPU decides about it (radiance_cache.h).
//   test_radiance_cache          on the GPU
//   test_radiance_cache --cpu    the same shader in C++, on eight threads
// Damaged tables and the mistake with threads are tried on the CPU only.
#include "base/compute.h"
#include "base/radiance_cache.h"
#include "base/tests/cpu_shader.h"

#include <bit>
#include <cmath>
#include <cstdio>
#include <map>
#include <random>
#include <set>

extern "C" void cache_add_samples(CpuGroups*, void*, void*);
extern "C" void cache_resolve_all(CpuGroups*, void*, void*);
extern "C" void cache_read_samples(CpuGroups*, void*, void*);

namespace {

int failures = 0;
#define CHECK(condition)                                             \
    do {                                                             \
        if (!(condition)) {                                          \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures;                                              \
        }                                                            \
    } while (false)

// Must match radiance_cache.slang and test_cache_probe.slang.
constexpr uint32_t kGlow = 260, kNoNormal = 261, kNoLimit = 262, kNoRules = 263, kNoAtomics = 264;
constexpr uint32_t kMostSamples = 4000;
constexpr float kMostLight = 256.0f;
struct Counters {
    uint32_t filled = 0, refused = 0;
};
struct Sample {
    glm::vec3 position = {1.23f, 0, -4.56f};
    float roughness = 1;
    glm::vec3 normal = {0, 1, 0};
    float u = 0.5f;
    glm::vec4 light = {1, 1, 1, 0};
    float travelled = 100, pdf = 0.3f, unused[2] = {};
};
struct Answer {
    glm::vec4 light, at_end, cell;
    bool known() const { return light.w == 1; }
    bool ends() const { return at_end.w == 1; }
};
struct Push {
    VkDeviceAddress cache, samples, answers;
    uint32_t count, threads;
};

// A table, on whichever side it is tested.
class Table {
public:
    Table(Gpu* gpu, const CacheSettings& settings, uint32_t mistake = 0) : gpu_(gpu), settings_(cache_settings_checked(settings)), mistake_(mistake)
    {
        const size_t cells = settings_.cells;
        keys.assign(cells + 2 * kGuard, kGuardValue);
        sums.assign(4 * cells + 2 * kGuard, kGuardValue);
        light.assign(cells + 2 * kGuard, glm::vec4(std::bit_cast<float>(kGuardValue)));
        std::fill_n(keys.begin() + kGuard, cells, 0u);
        std::fill_n(sums.begin() + kGuard, 4 * cells, 0u);
        std::fill_n(light.begin() + kGuard, cells, glm::vec4(0));
        if (gpu_) create();
    }
    Table(const Table&) = delete;
    ~Table()
    {
        if (!gpu_) return;
        for (GpuBuffer* b : {&frame_, &keys_, &sums_, &light_, &counters_}) buffer_destroy(*gpu_, *b);
        for (VkPipeline p : pipelines_) vkDestroyPipeline(gpu_->device, p, nullptr);
        vkDestroyPipelineLayout(gpu_->device, layout_, nullptr);
    }

    // Each sample `times` times, all at once.
    void add(const std::vector<Sample>& samples, uint32_t times = 1)
    {
        const uint32_t threads = static_cast<uint32_t>(samples.size()) * times;
        run(0, samples, threads, (threads + 63) / 64, nullptr);
    }
    void resolve(float kept)
    {
        kept_ = kept;
        run(1, {}, 0, settings_.cells / kCacheBucket / 64, nullptr);
        ++frame;
    }
    std::vector<Answer> read(const std::vector<Sample>& samples)
    {
        std::vector<Answer> answers(samples.size());
        run(2, samples, 0, (static_cast<uint32_t>(samples.size()) + 63) / 64, &answers);
        return answers;
    }
    Answer read(const Sample& sample) { return read(std::vector<Sample>{sample})[0]; }

    bool guards_intact() const
    {
        const auto intact = [](const auto& items, auto guard) {
            for (size_t i = 0; i < kGuard; ++i) {
                if (std::memcmp(&items[i], &guard, sizeof(guard)) || std::memcmp(&items[items.size() - 1 - i], &guard, sizeof(guard))) return false;
            }
            return true;
        };
        return intact(keys, kGuardValue) && intact(sums, kGuardValue) && intact(light, glm::vec4(std::bit_cast<float>(kGuardValue)));
    }

    static constexpr size_t kGuard = 64;
    static constexpr uint32_t kGuardValue = 0x41414141;
    glm::vec3 camera = {0, 0, 0};
    std::vector<uint32_t> keys, sums;      // the CPU's, with a border that must stay as it is
    std::vector<glm::vec4> light;
    Counters counters;                     // since the table was made
    uint32_t frame = 0;

private:
    static constexpr CpuEntry kEntries[] = {cache_add_samples, cache_resolve_all, cache_read_samples};
    static constexpr const char* kNames[] = {"cache_add_samples", "cache_resolve_all", "cache_read_samples"};

    void create()
    {
        const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
        const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Push)};
        const VkPipelineLayoutCreateInfo layout_info = {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .pushConstantRangeCount = 1, .pPushConstantRanges = &range};
        const Counters none;
        bool ok = buffer_create(*gpu_, sizeof(CacheFrame), usage, true, frame_) &&
                  buffer_create_with_data(*gpu_, usage, keys.data() + kGuard, settings_.cells * 4ull, keys_) &&
                  buffer_create_with_data(*gpu_, usage, sums.data() + kGuard, settings_.cells * 16ull, sums_) &&
                  buffer_create_with_data(*gpu_, usage, light.data() + kGuard, settings_.cells * 16ull, light_) &&
                  buffer_create_with_data(*gpu_, usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, &none, sizeof(none), counters_) &&
                  vkCreatePipelineLayout(gpu_->device, &layout_info, nullptr, &layout_) == VK_SUCCESS;
        for (int i = 0; i < 3; ++i) ok = ok && compute_pipeline_create(*gpu_, "test_cache_probe.spv", kNames[i], layout_, pipelines_[i]);
        if (!ok) {
            std::printf("FAIL: cannot set the GPU up\n");
            std::exit(1);
        }
    }

    void run(int entry, const std::vector<Sample>& samples, uint32_t threads, uint32_t groups, std::vector<Answer>* answers)
    {
        CacheFrame table = cache_frame(settings_, camera, kept_, mistake_, frame);
        Push push = {.count = static_cast<uint32_t>(samples.size()), .threads = threads};
        if (gpu_) {
            const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
            GpuBuffer in, out;
            const std::vector<Answer> none(std::max<size_t>(samples.size(), 1));
            const std::vector<Sample> some = samples.empty() ? std::vector<Sample>(1) : samples;
            bool ok = buffer_create_with_data(*gpu_, usage, some.data(), some.size() * sizeof(Sample), in) &&
                      buffer_create_with_data(*gpu_, usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, none.data(), none.size() * sizeof(Answer), out);
            table.keys = buffer_address(*gpu_, keys_);
            table.sums = buffer_address(*gpu_, sums_);
            table.light = buffer_address(*gpu_, light_);
            table.counters = buffer_address(*gpu_, counters_);
            ok = ok && buffer_write(*gpu_, frame_, &table, sizeof(table));
            push.cache = buffer_address(*gpu_, frame_);
            push.samples = buffer_address(*gpu_, in);
            push.answers = buffer_address(*gpu_, out);
            ok = ok && gpu_run_commands(*gpu_, [&](VkCommandBuffer cmd) {
                vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipelines_[entry]);
                vkCmdPushConstants(cmd, layout_, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
                vkCmdDispatch(cmd, groups, 1, 1);
            });
            ok = ok && buffer_read(*gpu_, counters_, &counters, sizeof(counters));
            if (answers) ok = ok && buffer_read(*gpu_, out, answers->data(), answers->size() * sizeof(Answer));
            CHECK(ok);
            buffer_destroy(*gpu_, in);
            buffer_destroy(*gpu_, out);
            return;
        }
        const auto address = [](auto* p) { return reinterpret_cast<VkDeviceAddress>(p); };
        table.keys = address(keys.data() + kGuard);
        table.sums = address(sums.data() + kGuard);
        table.light = address(light.data() + kGuard);
        table.counters = address(&counters);
        push.cache = address(&table);
        push.samples = address(samples.data());
        push.answers = address(answers ? answers->data() : nullptr);
        std::atomic<uint32_t> next = 0;
        const auto work = [&] {
            void* globals[] = {&push};
            for (uint32_t g = next++; g < groups; g = next++) {
                CpuGroups group = {{g, 0, 0}, {g + 1, 1, 1}};
                kEntries[entry](&group, nullptr, globals);
            }
        };
        std::vector<std::thread> threads_of_cpu;
        for (int i = 0; i < 8; ++i) threads_of_cpu.emplace_back(work);
        for (std::thread& t : threads_of_cpu) t.join();
    }

    Gpu* gpu_;
    CacheSettings settings_;
    uint32_t mistake_;
    float kept_ = 0;
    GpuBuffer frame_, keys_, sums_, light_, counters_;
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkPipeline pipelines_[3] = {};
};

bool about(double a, double b, double allowed) { return std::abs(a - b) <= allowed; }

// So many different pieces of a floor, one in each cell of the size used.
std::vector<Sample> floor_pieces(int count, float size)
{
    std::vector<Sample> samples;
    for (int i = 0; i < count; ++i) {
        Sample s;
        s.position = {static_cast<float>(i % 100) * size, 0, static_cast<float>(i / 100) * size};
        s.light = glm::vec4(glm::vec3(0.1f, 0.2f, 0.3f) * static_cast<float>(1 + i % 7), 0);
        samples.push_back(s);
    }
    return samples;
}

// Many threads into few cells and into many: nothing may get lost, and no
// cell may exist twice.
void test_threads(Gpu* gpu)
{
    CacheSettings settings = {.cells = 1u << 14, .cell = 0.0001f, .smallest = 0.1f};   // all cells 0.1 m
    for (const int pieces : {1, 5, 2000}) {
        Table table(gpu, settings);
        const std::vector<Sample> samples = floor_pieces(pieces, 0.1f);
        const uint32_t times = 3000;
        table.add(samples, pieces == 2000 ? 100 : times);
        table.resolve(0);
        CHECK(table.counters.filled == static_cast<uint32_t>(pieces) && table.counters.refused == 0);
        const std::vector<Answer> answers = table.read(samples);
        uint32_t wrong = 0;
        for (int i = 0; i < pieces; ++i) {
            for (int c = 0; c < 3; ++c) wrong += !answers[i].known() || !about(answers[i].light[c], samples[i].light[c], 0.001);
        }
        CHECK(wrong == 0);
        CHECK(table.guards_intact());
        if (gpu) continue;
        std::set<uint32_t> keys;
        for (size_t i = Table::kGuard; i < table.keys.size() - Table::kGuard; ++i) {
            if (table.keys[i] != 0) CHECK(keys.insert(table.keys[i]).second);
        }
        CHECK(std::all_of(table.sums.begin() + Table::kGuard, table.sums.end() - Table::kGuard, [](uint32_t s) { return s == 0; }));
    }
    if (gpu) return;
    // The same without atomics loses samples: how many a cell rests on. On a
    // busy computer the threads may happen to run one after the other, so not
    // every round has to lose some.
    for (const uint32_t mistake : {0u, kNoAtomics}) {
        Table table(nullptr, settings, mistake);
        bool lost = false;
        for (int round = 0; round < (mistake == 0 ? 10 : 1000) && !lost; ++round) {
            table.add(floor_pieces(1, 0.1f), kMostSamples - 32);
            table.resolve(0);
            float most = 0;
            for (size_t i = Table::kGuard; i < table.light.size() - Table::kGuard; ++i) most = std::max(most, table.light[i].w);
            lost = most != static_cast<float>(kMostSamples - 32);
        }
        CHECK(lost == (mistake != 0));
    }
}

// More pieces than there is room for: some are refused, nothing else happens.
void test_full(Gpu* gpu)
{
    CacheSettings settings = {.cells = 1, .cell = 0.0001f, .smallest = 0.1f};      // becomes 1024
    Table table(gpu, settings);
    const std::vector<Sample> samples = floor_pieces(5000, 0.1f);
    table.add(samples, 10);
    table.resolve(0);
    CHECK(table.counters.filled > 1000 && table.counters.filled <= 1024);
    CHECK(table.counters.refused == 10 * (5000 - table.counters.filled));
    const std::vector<Answer> answers = table.read(samples);
    uint32_t known = 0, wrong = 0;
    for (size_t i = 0; i < samples.size(); ++i) {
        known += answers[i].known();
        wrong += answers[i].known() && !about(answers[i].light.y, samples[i].light.y, 0.001);
    }
    CHECK(known == table.counters.filled && wrong == 0);
    CHECK(table.guards_intact());

    // How often a bucket overflows although the table is not full.
    for (const int share : {4, 2}) {
        Table larger(gpu, {.cells = 1u << 14, .cell = 0.0001f, .smallest = 0.1f});
        const int count = (1 << 14) / share;
        larger.add(floor_pieces(count, 0.1f));
        std::printf("a table filled to 1/%d refuses %.3f %% of the pieces\n", share, 100.0 * larger.counters.refused / count);
        CHECK(larger.counters.refused * 1000.0 <= count * (share == 4 ? 1.0 : 25.0));
    }
}

void test_numbers(Gpu* gpu)
{
    const CacheSettings settings = {.cells = 1u << 10, .samples = 1};
    // Far too much light, far too often: cut off, but no sum runs over.
    Sample bright;
    bright.light = glm::vec4(1e9f);
    Table table(gpu, settings);
    table.add({bright}, 3 * kMostSamples);
    table.resolve(0);
    CHECK(about(table.read(bright).light.x, kMostLight, 0.001 * kMostLight));

    // Hardly any: rounded by chance, right on average.
    std::vector<Sample> dark(3000);
    std::mt19937 random(1);
    for (Sample& s : dark) {
        s.light = glm::vec4(3e-5f);
        s.u = std::uniform_real_distribution<float>(0, 0.99999f)(random);
    }
    Table night(gpu, settings);
    night.add(dark);
    night.resolve(0);
    CHECK(about(night.read(dark[0]).light.x, 3e-5, 0.6e-5));

    // What is no number is not taken; what is below 0 counts as 0.
    Sample one, broken, negative;
    broken.light = {std::nanf(""), 1, 1, 0};
    negative.light = glm::vec4(-5);
    Table odd(gpu, settings);
    odd.add({broken, one}, 50);
    odd.resolve(0);
    CHECK(about(odd.read(one).light.x, 1, 0.001));
    odd.add({negative}, 50);
    odd.resolve(0);
    CHECK(odd.read(one).known() && odd.read(one).light.x == 0);
}

// Bounces meet a surface from all sides, and it sends each of them a different
// light. A cell knows one light only. That is wrong for each, but on average
// exactly what went in must come out again: here a black floor that shines the
// more, the flatter one looks at it.
void test_mean(Gpu* gpu)
{
    std::mt19937 random(3);
    std::uniform_real_distribution<float> any(0, 1);
    std::vector<Sample> looks(3000);
    double light = 0;
    for (Sample& s : looks) {
        const float up = std::sqrt(any(random));             // most look from above
        s.light = glm::vec4(0.02f + 0.98f * std::pow(1 - up, 5.0f));
        light += s.light.x / static_cast<double>(looks.size());
    }
    Table table(gpu, {.cells = 1u << 10});
    table.add(looks);
    table.resolve(0);
    double read = 0;
    for (const Answer& a : table.read(looks)) read += a.light.x / static_cast<double>(looks.size());
    CHECK(about(read / light, 1, 0.003));
}

void test_cells(Gpu* gpu)
{
    const CacheSettings settings = {.cells = 1u << 12, .cell = 0.03f, .smallest = 0.02f};
    Table table(gpu, settings);
    // Between half of cell * distance and all of it, never below the smallest.
    std::vector<Sample> away;
    for (float d = 0.01f; d < 5000; d *= 1.1f) {
        Sample s;
        s.position = {d, 0, 0};
        away.push_back(s);
    }
    const std::vector<Answer> sizes = table.read(away);
    for (size_t i = 0; i < away.size(); ++i) {
        const float size = sizes[i].cell.x, wanted = 0.03f * away[i].position.x;
        CHECK(size >= 0.0199f && (size <= 0.0201f || (size <= wanted * 1.001f && size >= wanted * 0.499f)));
    }

    // Two sides of one wall. Without the normal in the key they are one.
    for (const uint32_t mistake : {0u, kNoNormal}) {
        Table wall(gpu, settings, mistake);
        Sample lit, dark;
        lit.normal = {1, 0, 0};
        dark.normal = {-1, 0, 0};
        dark.light = glm::vec4(0);
        wall.add({lit, dark}, 100);
        wall.resolve(0);
        CHECK(about(wall.read(dark).light.x, mistake ? 0.5 : 0, 0.001));
        CHECK(about(wall.read(lit).light.x, mistake ? 0.5 : 1, 0.001));
    }

    // A wall at a round number, seen a rounding error before and behind it.
    Table edge(gpu, settings);
    uint32_t split = 0;
    for (int i = -20; i <= 20; ++i) {
        Sample before, behind;
        before.normal = behind.normal = {1, 0, 0};
        before.position = {static_cast<float>(i) * 0.5f - 2e-6f, 0.1234f, 3};
        behind.position = {static_cast<float>(i) * 0.5f + 2e-6f, 0.1234f, 3};
        edge.add({before}, 10);
        edge.resolve(0);
        split += !edge.read(behind).known();
    }
    CHECK(split == 0);
}

void test_history(Gpu* gpu)
{
    const CacheSettings settings = {.cells = 1u << 10};
    Sample s, off;
    off.light = glm::vec4(0);
    const float kept = 1 - 1 / settings.frames;
    for (const uint32_t mistake : {0u, kNoLimit}) {
        // The sun is switched off. After three times the number of frames to
        // be remembered a twentieth may be left.
        Table table(gpu, settings, mistake);
        for (int i = 0; i < 100; ++i) {
            table.add({s}, 4);
            table.resolve(kept);
        }
        CHECK(about(table.read(s).light.x, 1, 0.001));
        for (int i = 0; i < 48; ++i) {
            table.add({off}, 4);
            table.resolve(kept);
        }
        CHECK((table.read(s).light.x < 0.06f) == (mistake == 0));
        // Told that the light has changed, it forgets at once.
        table.add({s}, 20);
        table.resolve(0);
        CHECK(about(table.read(s).light.x, 1, 0.001) == (mistake == 0));
        // And without new samples the cell is free again some time later.
        table.counters.filled = 0;
        bool known = true;
        for (int i = 0; i < 200; ++i) {
            table.resolve(kept);
            const bool now = table.read(s).known();
            CHECK(known || !now);
            known = now;
        }
        CHECK(known == (mistake != 0));
        if (!gpu) {
            const bool gone = std::all_of(table.keys.begin() + Table::kGuard, table.keys.end() - Table::kGuard, [](uint32_t k) { return k == 0; });
            CHECK(gone == (mistake == 0));
        }
    }
}

void test_rules(Gpu* gpu)
{
    const CacheSettings settings = {.cells = 1u << 10};
    for (const uint32_t mistake : {0u, kNoRules}) {
        Table table(gpu, settings, mistake);
        Sample s;
        table.add({s}, 3);
        table.resolve(0);
        CHECK(!table.read(s).known());                       // 3 samples are too few
        table.add({s}, 100);
        table.resolve(0);
        const Answer known = table.read(s);
        CHECK(known.known() && known.ends());
        const float size = known.cell.x;
        Sample near_by = s, sure = s, smooth = s;
        near_by.travelled = 0.9f * size;                     // from the same cell, perhaps
        sure.travelled = 3 * size;
        sure.pdf = 100;                                      // a cone 0.34 cells wide
        smooth.roughness = 0.1f;
        CHECK(table.read(near_by).ends() == (mistake != 0));
        CHECK(table.read(sure).ends() == (mistake != 0));
        CHECK(table.read(smooth).ends() == (mistake != 0));
        sure.travelled = 12 * size;                          // now it is 1.35 wide
        CHECK(table.read(sure).ends());
        Sample mirror = s;
        mirror.roughness = 0.1f;
        mirror.position.x += 5;
        table.add({mirror}, 100);
        CHECK(table.read(mirror).light.w == 0);              // not stored either
    }
}

// A table full of nonsense: wrong light at worst. Only on the CPU.
void test_damage()
{
    std::mt19937 random(7);
    for (int round = 0; round < 20; ++round) {
        Table table(nullptr, {.cells = 1u << 10});
        for (size_t i = Table::kGuard; i < table.keys.size() - Table::kGuard; ++i) table.keys[i] = random();
        for (size_t i = Table::kGuard; i < table.sums.size() - Table::kGuard; ++i) table.sums[i] = random();
        for (size_t i = Table::kGuard; i < table.light.size() - Table::kGuard; ++i) {
            for (int c = 0; c < 4; ++c) table.light[i][c] = std::bit_cast<float>(static_cast<uint32_t>(random()));
        }
        std::vector<Sample> samples = floor_pieces(3000, 0.07f);
        for (int i = 0; i < 200; ++i) {
            Sample& s = samples[static_cast<size_t>(i) * 7];
            for (int c = 0; c < 3; ++c) s.position[c] = std::bit_cast<float>(static_cast<uint32_t>(random()));   // NaN and infinity too
        }
        for (int frame = 0; frame < 3; ++frame) {
            table.add(samples, 3);
            table.resolve(0.9f);
            for (const Answer& a : table.read(samples)) CHECK(!a.known() || (std::isfinite(a.light.x) && std::isfinite(a.light.y) && std::isfinite(a.light.z)));
        }
        CHECK(table.guards_intact());
    }
}

void test_decisions()
{
    // Sizes: a power of two within the limits, whatever is asked for.
    CacheSettings s;
    CHECK(cache_set(s, "cache_cells", 3000) && s.cells == 4096);
    CHECK(cache_set(s, "cache_cells", 1e30f) && s.cells == kMaxCacheCells);
    CHECK(cache_set(s, "cache_cells", -5) && s.cells == kMinCacheCells);
    CHECK(cache_set(s, "cache_cells", std::nanf("")) && s.cells == kMinCacheCells);
    CHECK(cache_set(s, "cache_every", 0) && s.every == 1);
    CHECK(cache_set(s, "cache_smallest", 0) && s.smallest > 0);
    CHECK(cache_set(s, "cache_size", INFINITY) && s.cell == CacheSettings{}.cell);
    CHECK(!cache_set(s, "cache", 1) && !cache_set(s, "bounces", 1));
    CHECK(cache_frame({}, {}, 0, 0, 0).options.x == (1u << 17) - 1);

    // The paths that fill it: a twenty-fifth, in bands within the limits.
    CHECK(cache_fill_extent({1280, 720}, {}).width == 256 && cache_fill_extent({1280, 720}, {}).height == 144);
    CHECK(cache_fill_extent({1281, 721}, {}).width == 257 && cache_fill_extent({1281, 721}, {}).height == 145);
    for (const VkExtent2D size : {VkExtent2D{1280, 720}, VkExtent2D{3840, 2160}, VkExtent2D{1, 1}, VkExtent2D{16384, 16384}}) {
        for (const uint32_t every : {1u, 5u}) {
            const VkExtent2D blocks = cache_fill_extent(size, {.every = every});
            uint32_t row = 0;
            uint64_t paths = 0;
            for (const PathBand& band : cache_fill_bands(size, {.every = every})) {
                CHECK(band.first_row == row && band.sample == 0);
                CHECK(uint64_t{band.row_count} * blocks.width * (kCacheMostStops + 2) <= kMaxPathSegmentsPerDispatch);
                row += band.row_count;
                paths += uint64_t{band.row_count} * blocks.width;
            }
            CHECK(paths * path_rays(kCacheMostStops + 1) <= kMaxPathRaysPerFrame);
            if (size.width <= 3840 && every == 5) CHECK(row == blocks.height);
        }
    }

    // How fast to forget.
    const auto sun = [](float degrees, float strength = 3, float sky = 1) {
        const float a = glm::radians(degrees);
        return PathLight{{std::cos(a), std::sin(a), 0, 0}, {strength, strength, strength, sky}};
    };
    const auto remembered = [](float kept) { return 1 / (1 - kept); };
    CHECK(about(remembered(cache_kept(sun(30), sun(30), 16)), 16, 0.01));
    CHECK(about(remembered(cache_kept(sun(30), sun(30.01f), 16)), 16, 0.01));     // a sun that crosses the sky in 5 minutes
    CHECK(about(remembered(cache_kept(sun(30), sun(30.2f), 16)), 5, 0.1));        // the mean lags by one degree
    CHECK(cache_kept(sun(30), sun(31.1f), 16) == 0 && cache_kept(sun(30), sun(120), 16) == 0 && cache_kept(sun(0), sun(180), 16) == 0);
    CHECK(cache_kept(sun(30), sun(30, 1), 16) == 0 && cache_kept(sun(30, 0), sun(30), 16) == 0);
    CHECK(about(remembered(cache_kept(sun(30), sun(30, 3.03f), 16)), 5, 0.1));
    CHECK(cache_kept(sun(30), sun(30, 3, 0), 16) == 0);
    CHECK(about(remembered(cache_kept(sun(30, 0), sun(90, 0), 16)), 16, 0.01));   // no sun, so no matter where
    CHECK(cache_kept(sun(30), sun(std::nanf("")), 16) == 0);
}

void test_table(Gpu* gpu)
{
    test_threads(gpu);
    test_full(gpu);
    test_numbers(gpu);
    test_mean(gpu);
    test_cells(gpu);
    test_history(gpu);
    test_rules(gpu);
}

}   // namespace

int main(int argc, char** argv)
{
    static_assert(kGlow == 260 && sizeof(Sample) == 64 && sizeof(Answer) == 48);
    if (argc == 2 && std::strcmp(argv[1], "--cpu") == 0) {
        test_decisions();
        test_table(nullptr);
        test_damage();
        if (failures == 0) std::printf("radiance cache ok (on the CPU)\n");
        return failures == 0 ? 0 : 1;
    }
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false}, gpu)) return 1;
    test_table(&gpu);
    gpu_destroy(gpu);
    if (failures > 0 || validation_error_count() > 0) return 1;
    std::printf("radiance cache ok\n");
    return 0;
}
