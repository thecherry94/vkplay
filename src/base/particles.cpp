#include "base/particles.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/log.h"
#include "base/model.h"
#include "base/panes.h"
#include "base/pipeline.h"
#include "base/platform.h"
#include "base/vk_util.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <utility>

namespace {

static_assert(offsetof(ParticlesFrame, clock) == 256 && offsetof(ParticlesFrame, film) == 272 && offsetof(ParticlesFrame, waters) == 320 && offsetof(ParticlesFrame, fires) == 336 &&
              offsetof(ParticlesFrame, sources) == 464 && offsetof(ParticlesFrame, rectangles) == 976 && offsetof(ParticlesFrame, shown) == 1296 &&
              offsetof(ParticlesFrame, vertices) == 1616 && sizeof(ParticlesFrame) == 1656 && sizeof(SparkSource) == 64 && sizeof(SparkState) == 32);
// One dispatch, at worst with a ray for every step of every spark's life.
static_assert(uint64_t{kMostSparks} * kLongestSpark <= kMaxPathSegmentsPerDispatch);

constexpr uint32_t kWorld = 6, kMirrored = 7, kFrame = 8;       // bindings in shaders/particles.slang
constexpr VkShaderStageFlags kStages = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
constexpr uint32_t kContactSparks = 110;
constexpr uint32_t kFlameLampPieces = 12;       // around each fire, two triangles each
// What that band must send out to give as much light as the flames, for each metre that the fire is wide (test_particles adds them up).
constexpr double kRingLight = 15.3, kHeapLight = 4.3;

std::string_view next_word(std::string_view& rest)
{
    rest.remove_prefix(std::min(rest.find_first_not_of(" \t\r,"), rest.size()));
    const std::string_view word = rest.substr(0, rest.find_first_of(" \t\r,"));
    rest.remove_prefix(word.size());
    return word;
}

bool within(float x, float least, float most) { return x >= least && x <= most; }

bool parse_line(std::string_view rest, ParticleLines& out)
{
    const std::string_view kind = next_word(rest);
    if (kind.empty()) return true;
    if (kind == "glow") {
        const std::string_view follows = next_word(rest);
        rest.remove_prefix(std::min(rest.find_first_not_of(" \t"), rest.size()));
        rest = rest.substr(0, rest.find_last_not_of(" \t\r") + 1);      // names have spaces in them
        if ((follows != "fire" && follows != "contact") || rest.empty()) return false;
        out.glows.push_back({follows == "fire" ? SparkKind::Fire : SparkKind::Contact, std::string(rest)});
        return true;
    }
    float v[7] = {};
    size_t count = 0;
    for (std::string_view word = next_word(rest); !word.empty(); word = next_word(rest)) {
        const char* end = word.data() + word.size();
        if (count == std::size(v)) return false;
        const auto [ptr, ec] = std::from_chars(word.data(), end, v[count]);
        if (ec != std::errc() || ptr != end || !(std::abs(v[count]) <= 1e4f)) return false;
        ++count;
    }
    const glm::vec3 at = {v[0], v[1], v[2]};
    if (kind == "flames" && count == 7 && out.flames.size() < kMostFires && within(v[3], 0, 10) && within(v[4], 0.01f, 5) && within(v[5], 0.02f, 10) && within(v[6], -2, 2)) {
        out.flames.push_back({at, v[3], v[4], v[5], v[6]});
    } else if (kind == "sparks" && count == 6 && out.sparks.size() < kMostSparkSources && within(v[3], 0, 10) && within(v[4], 0.1f, 200) && within(v[5], 0, 20)) {
        out.sparks.push_back({.kind = SparkKind::Fire, .from = at, .radius = v[3], .rate = v[4], .towards = {0, v[5], 0}});
    } else if (kind == "contact" && count == 7 && out.sparks.size() < kMostSparkSources && glm::length(glm::vec3(v[3], v[4], v[5])) <= 20 && within(v[6], 6, 3600)) {
        out.sparks.push_back({.kind = SparkKind::Contact, .from = at, .radius = 0.01f, .towards = {v[3], v[4], v[5]}, .every = v[6]});
    } else if (kind == "wind" && count == 2 && glm::length(glm::vec2(v[0], v[1])) <= 30) {
        out.wind = {v[0], v[1]};
    } else if (kind == "water" && count == 1 && out.waters.size() < kMostWaters) {
        out.waters.push_back(v[0]);
    } else {
        return false;
    }
    return true;
}

// From 0 to 1, for a whole number.
double number_for(uint64_t n, uint32_t which)
{
    uint32_t h = static_cast<uint32_t>(n) * 0x8da6b343u ^ static_cast<uint32_t>(n >> 32) * 0xcb1ab31fu ^ which * 0xd8163841u;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    return ((h ^ (h >> 15)) >> 8) / 16777216.0;
}
// Smooth and uneven, from -1 to 1, about `x` changes of direction per unit.
double wander(double x, uint32_t which)
{
    const double low = std::floor(x), part = x - low, w = part * part * (3 - 2 * part);
    const auto n = static_cast<uint64_t>(static_cast<int64_t>(low));
    return 2 * (number_for(n, which) * (1 - w) + number_for(n + 1, which) * w) - 1;
}

uint32_t steps_of(double seconds) { return static_cast<uint32_t>(std::max(seconds * kStepsPerSecond, 1.0)); }

uint32_t slots_of(const SparkLine& s)
{
    if (s.kind == SparkKind::Contact) return kContactSparks;
    // Of its lives 28 % come in lively moments, when all of them fly, and otherwise 30 %.
    return static_cast<uint32_t>(std::clamp(s.rate * (static_cast<float>(kLongestSpark) / kStepsPerSecond) / 0.5f, 1.0f, 512.0f));
}

}   // namespace

bool parse_particles(std::string_view text, ParticleLines& out, uint32_t& line)
{
    ParticleLines lines;
    for (line = 1; !text.empty(); ++line) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view rest = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        if (!parse_line(rest.substr(0, rest.find('#')), lines)) return false;
    }
    uint32_t sparks = 0;
    for (const SparkLine& s : lines.sparks) sparks += slots_of(s);
    if (sparks > kMostSparks) return false;
    line = 0;
    out = std::move(lines);
    return true;
}

ParticleLines particles_of_model(const std::filesystem::path& model)
{
    const std::filesystem::path file = model.parent_path() / "particles.txt";
    std::error_code error;
    std::vector<uint8_t> bytes;
    if (model.empty() || !std::filesystem::is_regular_file(file, error)) return {};
    ParticleLines lines;
    uint32_t line = 0;
    if (!read_file(file, bytes) || !parse_particles({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, lines, line)) {
        log_warn("no fire and no sparks: line {} of '{}' is none that base/particles.h knows, or there are too many", line, path_text(file));
        return {};
    }
    log_info("{} fires and {} sources of sparks, switched on with --set particles=1", lines.flames.size(), lines.sparks.size());
    return lines;
}

// book-begin: fire-level
// The light of a wood fire goes up and down by about a quarter, slowly and unevenly. A fire half a metre wide
// puffs twice a second (1.5 / sqrt(width in metres), Cetegen and Ahmed 1993), its single tongues faster and weaker.
float fire_level(double clock)
{
    return static_cast<float>(1 + 0.22 * wander(clock * 1.1, 1) + 0.20 * wander(clock * 3.7, 2) + 0.09 * wander(clock * 9.0, 3));
}
// book-end: fire-level

// book-begin: contact
// Somewhere in the first part of each turn it fails: the light goes, comes back weakly, goes once more, and is there again.
// Never more than two flashes in a second.
ContactTurn contact_turn(double clock, double every)
{
    // In whole steps, as the sparks count.
    const uint64_t period = steps_of(every);
    ContactTurn t;
    t.number = static_cast<uint64_t>(std::max(clock, 0.0) * kStepsPerSecond) / period;
    t.begins = static_cast<double>(t.number * period) / kStepsPerSecond;
    t.fails = every * (0.05 + 0.30 * number_for(t.number, 11));
    const double weak = t.fails + 0.16 + 0.2 * number_for(t.number, 12);
    t.again = weak + 0.22 + 0.25 * number_for(t.number, 13);
    t.ends = t.again + 0.25 + 0.55 * number_for(t.number, 14);
    return t;
}
float contact_level(double clock, double every)
{
    const ContactTurn t = contact_turn(clock, every);
    const double since = clock - t.begins, weak = t.fails + 0.16 + 0.2 * number_for(t.number, 12);
    if (since < t.fails || since >= t.ends) return 1.0f;
    return since >= weak && since < t.again ? 0.35f : 0.02f;
}
// book-end: contact

float glow_level(const ParticleLines& lines, SparkKind follows, double clock)
{
    if (follows == SparkKind::Fire) return fire_level(clock);
    for (const SparkLine& s : lines.sparks) {
        if (s.kind == SparkKind::Contact) return contact_level(clock, s.every);
    }
    return 1.0f;
}

std::vector<Flicker> flickers_of(const ParticleLines& lines, ModelData& data)
{
    std::vector<Flicker> out;
    for (const GlowLine& glow : lines.glows) {
        const size_t before = out.size();
        for (uint32_t i = 0; i < data.materials.size(); ++i) {
            MaterialData& m = data.materials[i];
            if (m.name != glow.material || m.flickers) continue;
            m.flickers = true;
            out.push_back({.material = i, .follows = glow.follows, .emissive = m.emissive});
        }
        if (out.size() == before) log_warn("no material is called '{}', so nothing flickers there", glow.material);
    }
    return out;
}

bool flicker_record(std::span<Flicker> flickers, const ParticleLines& lines, double clock, bool on, const ParticleSettings& settings, VkCommandBuffer cmd,
                    const GpuBuffer& materials)
{
    const VkPipelineStageFlags2 all = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, transfer = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
    bool changed = false;
    for (Flicker& f : flickers) {
        const float level = !on ? 1.0f : settings.glow >= 0 ? settings.glow : glow_level(lines, f.follows, clock);
        f.before = f.level;
        if (level == f.level) continue;
        // The frame before may still be reading.
        if (!changed) memory_barrier(cmd, all, VK_ACCESS_2_MEMORY_READ_BIT, transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        changed = true;
        f.level = level;
        const glm::vec3 emissive = f.emissive * level;
        vkCmdUpdateBuffer(cmd, materials.buffer, f.material * sizeof(GpuMaterial) + offsetof(GpuMaterial, emissive), sizeof(emissive), &emissive);
    }
    if (changed) memory_barrier(cmd, transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT, all, VK_ACCESS_2_MEMORY_READ_BIT);
    return changed;
}

// ---- The light of flames --------------------------------------------------------

namespace {

constexpr double kFlamePhase = 3.7;     // FlameBed::shape.w of the first, second, ... bed

// smooth_noise in shaders/steam_column.slang.
double smooth_noise(glm::dvec3 p)
{
    const auto stirred = [](int64_t at, uint32_t factor) {
        const uint32_t h = static_cast<uint32_t>(at) * factor;
        return h ^ (h >> 15);
    };
    const glm::dvec3 low = glm::floor(p), part = p - low, w = part * part * (3.0 - 2.0 * part);
    double sum = 0;
    for (int i = 0; i < 8; ++i) {
        const glm::ivec3 o = {i & 1, i >> 1 & 1, i >> 2};
        const int64_t x = static_cast<int64_t>(low.x) + o.x, y = static_cast<int64_t>(low.y) + o.y, z = static_cast<int64_t>(low.z) + o.z;
        uint32_t h = (stirred(x, 0x8da6b343u) ^ stirred(y & 127, 0xd8163841u) ^ stirred(z, 0xcb1ab31fu)) * 0x2c1b3c6du;
        h = (h ^ (h >> 13)) * 0x297a2d39u;
        sum += (h >> 8) / 16777216.0 * (o.x ? w.x : 1 - w.x) * (o.y ? w.y : 1 - w.y) * (o.z ? w.z : 1 - w.z);
    }
    return sum;
}

}   // namespace

double flame_burns(const FlameLine& flame, uint32_t number, glm::dvec3 place, double seconds)
{
    const glm::dvec3 d = place - glm::dvec3(flame.middle);
    const double own = kFlamePhase * number;
    return std::clamp(1.9 * smooth_noise({d.x * 6 + own, seconds * 0.8, d.z * 6 + 2 * own}) - 0.3, 0.0, 1.0);
}

std::vector<LightTriangle> flame_lamps(const ParticleLines& lines, double clock)
{
    std::vector<LightTriangle> lamps;
    const double strength = clock < 0 ? 1.0 : fire_level(clock), seconds = std::fmod(std::max(clock, 0.0), 4096.0);
    for (uint32_t number = 0; number < lines.flames.size(); ++number) {
        const FlameLine& f = lines.flames[number];
        // A heap burns on a smaller ring than its edge.
        const double ring = f.radius > 0 ? f.radius + 0.15 * f.lean : 0.45 * f.width, pi = 3.14159265358979;
        for (uint32_t i = 0; i < kFlameLampPieces; ++i) {
            const auto at = [&](double turn) { return glm::dvec3(f.middle) + ring * glm::dvec3(std::sin(turn), 0, std::cos(turn)); };
            const glm::dvec3 a = at(2 * pi * i / kFlameLampPieces), b = at(2 * pi * (i + 1) / kFlameLampPieces);
            const glm::vec3 low = {0, 0.14f * f.height, 0}, up = {0, 0.5f * f.height, 0}, along = b - a;
            const double burns = clock < 0 ? 0.68 : flame_burns(f, number, 0.5 * (a + b), seconds);
            // Hotter and higher where it burns well. As bright as the flames, but yellower than (1, 0.42, 0.09), which is their light:
            // red bricks beside them would be so bright a red that our tone mapper makes salmon of it.
            const glm::vec3 light = glm::vec3(0.93f, 0.445f, 0.05f) * static_cast<float>((f.radius > 0 ? kRingLight : kHeapLight) * strength * strength * burns * (0.4 + burns) * f.width);
            lamps.push_back({.corner = glm::vec3(a) + low, .edge1 = along, .edge2 = up, .light = light});
            lamps.push_back({.corner = glm::vec3(b) + low + up, .edge1 = -along, .edge2 = -up, .light = light});
        }
    }
    return lamps;
}

void flame_lamps_record(const ParticleLines& lines, double clock, bool on, const ParticleSettings& settings, VkCommandBuffer cmd, const GpuBuffer& lamps,
                        uint32_t count)
{
    const float light = !on || !settings.flames ? 0.0f : settings.glow >= 0 ? settings.glow : 1.0f;
    const std::vector<LightTriangle> now = flame_lamps(lines, std::max(clock, 0.0));
    if (count == 0 || now.size() != count) return;
    const VkPipelineStageFlags2 all = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, transfer = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
    memory_barrier(cmd, all, VK_ACCESS_2_MEMORY_READ_BIT, transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    for (uint32_t i = 0; i < count; ++i) {      // where they are and how often they are chosen does not change
        const glm::vec3 shines = now[i].light * light;
        vkCmdUpdateBuffer(cmd, lamps.buffer, i * sizeof(LightTriangle) + offsetof(LightTriangle, light), sizeof(shines), &shines);
    }
    memory_barrier(cmd, transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT, all, VK_ACCESS_2_MEMORY_READ_BIT);
}

glm::vec4 switched_lamp(std::span<const Flicker> flickers, const ParticleLines& lines)
{
    for (const Flicker& f : flickers) {
        if (f.follows != SparkKind::Contact || std::abs(f.level - f.before) < 0.1f) continue;
        for (const SparkLine& s : lines.sparks) {
            if (s.kind == SparkKind::Contact) return glm::vec4(s.from, 3.0f);
        }
    }
    return {};
}

ParticlesFrame particles_frame(const ParticleLines& lines, const ParticleSettings& settings, const ViewRays& output, const glm::mat4& view_proj,
                               const ViewRays& drawn, double clock, const MirrorDistance& distance)
{
    const auto waters = static_cast<uint32_t>(distance.image ? lines.waters.size() : 0);    // that can be drawn into
    clock = std::max(clock, 0.0);
    const auto step = static_cast<uint64_t>(clock * kStepsPerSecond);
    const VkExtent2D size = {output.size.x, output.size.y};
    ParticlesFrame f = {
        .to_screen = view_proj,
        .view = output,
        .drawn = drawn,
        // Single precision has no use for days: the clock of the swirls starts again after an hour.
        .clock = {std::fmod(clock, 4096.0), clock - static_cast<double>(step) / kStepsPerSecond, fire_level(clock), 1.0 / 48},
        .film = {settings.exposure, 0, 0, 0},
        .options = {step, 0, settings.mistake, 0},
        .more = {distance.in_x ? 1 : 0, 0, 1 + waters, 0},
    };
    for (size_t i = 0; i < lines.waters.size(); ++i) f.waters[static_cast<int>(i)] = lines.waters[i];
    if (settings.sparks) {
        for (const SparkLine& s : lines.sparks) {
            const bool fire = s.kind == SparkKind::Fire;
            // For a contact a turn lasts as many steps as there are until it may fail again.
            const ContactTurn turn = contact_turn(clock, s.every);
            f.sources[f.options.y++] = {.from = glm::vec4(s.from, s.radius), .towards = glm::vec4(s.towards, 0),
                                        .slots = {f.options.w, slots_of(s), fire ? kLongestSpark : steps_of(s.every), static_cast<uint32_t>(s.kind)},
                                        .turn = {turn.fails * kStepsPerSecond, turn.again * kStepsPerSecond},
                                        .wind = settings.wind ? lines.wind : glm::vec2(0)};
            f.options.w += slots_of(s);
        }
    }
    for (uint32_t i = 0; i < lines.flames.size(); ++i) {
        const FlameLine& l = lines.flames[i];
        f.fires[i] = {.middle = glm::vec4(l.middle, l.radius), .shape = {l.width, l.height, l.lean, kFlamePhase * i}};
        const float reach = l.radius + l.width + std::max(l.lean, 0.0f) + 0.121f, high = 1.3f * f.clock.z * l.height;       // flames_reach, flames_high in flames.slang
        for (uint32_t water = 0; settings.flames && water <= waters; ++water) {
            float low = l.middle.y, top = low + high;
            if (water > 0) {
                if (low < lines.waters[water - 1]) continue;       // it burns below this water
                low = 2 * lines.waters[water - 1] - top;
                top = low + high;
            }
            VkRect2D r;
            if (!pane_area({l.middle.x - reach, low, l.middle.z - reach}, {l.middle.x + reach, top, l.middle.z + reach}, view_proj, size, r)) continue;
            const glm::vec2 whole = {size.width, size.height};
            f.rectangles[f.more.y] = glm::vec4(glm::vec2(r.offset.x, r.offset.y) / whole, glm::vec2(static_cast<float>(r.offset.x) + static_cast<float>(r.extent.width), static_cast<float>(r.offset.y) + static_cast<float>(r.extent.height)) / whole);
            f.shown[f.more.y++] = {i, water, 0, 0};
        }
    }
    return f;
}

bool particles_create(Gpu& gpu, VkDescriptorSetLayout textures, VkFormat picture, ParticleLines lines, Particles& out)
{
    out.lines = std::move(lines);
    if (out.lines.empty()) return true;         // a wind alone needs no shaders
    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (uint32_t i = 0; i < kGBufferHdrBinding; ++i) bindings.push_back({i, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, kStages, nullptr});
    bindings.push_back({kWorld, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1, kStages, nullptr});
    bindings.push_back({kMirrored, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, kStages, nullptr});
    bindings.push_back({kFrame, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, kStages, nullptr});
    const VkDescriptorSetLayoutCreateInfo set = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    };
    if (vkCreateDescriptorSetLayout(gpu.device, &set, nullptr, &out.set_layout) != VK_SUCCESS || !pass_layout_create(gpu, textures, out.set_layout, 0, out.layout)) {
        log_error("cannot create the layouts for fire and sparks");
        return false;
    }
    for (GpuBuffer& frame : out.frames) {
        if (!buffer_create(gpu, sizeof(ParticlesFrame), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true, frame)) return false;
    }
    const std::vector<uint32_t> nobody(kMostSparks * sizeof(SparkState) / 4, 0xffffffff);
    GraphicsPipelineDesc desc = {
        .shader_file = "particles.spv",
        .vertex_entry = "vs_flames",
        .fragment_entry = gpu.quads_share ? "fs_flames_shared" : "fs_flames",
        .fragment_file = gpu.quads_share ? "flames_shared.spv" : nullptr,
        .color_format = picture,
        .cull = VK_CULL_MODE_NONE,
        .adds = true,
        .layout = out.layout,
    };
    if (!graphics_pipeline_create(gpu, desc, out.flames)) return false;
    desc.vertex_entry = "vs_sparks";
    desc.fragment_entry = "fs_sparks";
    desc.fragment_file = nullptr;
    return graphics_pipeline_create(gpu, desc, out.sparks) && compute_pipeline_create(gpu, "particles.spv", "cs_sparks", out.layout, out.follow) &&
           buffer_create_with_data(gpu, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, nobody.data(), nobody.size() * 4, out.states);
}

void particles_destroy(Gpu& gpu, Particles& particles)
{
    for (GpuBuffer& frame : particles.frames) buffer_destroy(gpu, frame);
    buffer_destroy(gpu, particles.states);
    for (VkPipeline pipeline : {particles.follow, particles.sparks, particles.flames}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (particles.layout) vkDestroyPipelineLayout(gpu.device, particles.layout, nullptr);
    if (particles.set_layout) vkDestroyDescriptorSetLayout(gpu.device, particles.set_layout, nullptr);
    particles = {};
}

namespace {

void push(VkCommandBuffer cmd, VkPipelineBindPoint point, const Particles& p, uint32_t slot, const GBuffer& gbuffer, const VkDescriptorImageInfo* mirrored, VkAccelerationStructureKHR tlas)
{
    const VkImageLayout readable = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    const VkDescriptorImageInfo images[] = {{.imageView = gbuffer.depth.view, .imageLayout = readable},
                                            {.imageView = gbuffer.base_metal.view, .imageLayout = readable},
                                            {.imageView = gbuffer.normal.view, .imageLayout = readable},
                                            {.imageView = gbuffer.geometric_normal.view, .imageLayout = readable},
                                            {.imageView = gbuffer.rough_occlusion.view, .imageLayout = readable}};
    const VkDescriptorBufferInfo frame = {.buffer = p.frames[slot].buffer, .range = sizeof(ParticlesFrame)};
    const VkWriteDescriptorSetAccelerationStructureKHR structure = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, .accelerationStructureCount = 1, .pAccelerationStructures = &tlas};
    std::vector<VkWriteDescriptorSet> writes;
    const auto add = [&](uint32_t binding, VkDescriptorType type) -> VkWriteDescriptorSet& {
        return writes.emplace_back(VkWriteDescriptorSet{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstBinding = binding, .descriptorCount = 1, .descriptorType = type});
    };
    add(kFrame, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER).pBufferInfo = &frame;
    add(kWorld, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR).pNext = &structure;
    if (mirrored) {
        for (uint32_t i = 0; i < std::size(images); ++i) add(i, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE).pImageInfo = &images[i];
        add(kMirrored, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE).pImageInfo = mirrored;
    }
    vkCmdPushDescriptorSet(cmd, point, p.layout, 1, static_cast<uint32_t>(writes.size()), writes.data());
}

}   // namespace

// book-begin: particles-trace
void particles_trace(Gpu& gpu, Particles& p, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const PathScene& scene, const GBuffer& gbuffer,
                     const ViewRays& output, const glm::mat4& view_proj, const ViewRays& drawn, double clock, const MirrorDistance& distance, const ParticleSettings& settings)
{
    p.count = p.rectangles = p.copies = 0;
    if (!p.states.buffer) return;
    ParticlesFrame data = particles_frame(p.lines, settings, output, view_proj, drawn, clock, distance);
    data.vertices = scene.vertices;
    data.indices = scene.indices;
    data.instances = scene.instances;
    data.materials = scene.materials;
    data.sparks = buffer_address(gpu, p.states);
    p.count = data.options.w;
    p.rectangles = data.more.y;
    p.copies = data.more.z;
    buffer_write(gpu, p.frames[slot], &data, sizeof(data));
    if (p.count == 0) return;
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p.layout, 0, 1, &scene.textures, 0, nullptr);
    push(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p, slot, gbuffer, nullptr, scene.tlas);
    const uint32_t timer = gpu_timer_begin(timers, cmd, "sparks move");
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p.follow);
    vkCmdDispatch(cmd, (p.count + 63) / 64, 1, 1);
    gpu_timer_end(timers, cmd, timer);
}
// book-end: particles-trace

// book-begin: particles-draw
void particles_draw(Particles& p, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& picture,
                    const MirrorDistance& distance, const PathScene& scene, VkPipelineStageFlags2 readers)
{
    if (p.count == 0 && p.rectangles == 0) return;
    const uint32_t timer = gpu_timer_begin(timers, cmd, "fire and sparks");
    const VkPipelineStageFlags2 drawing = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    const VkImageLayout readable = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, target = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    // What compute shaders have written, the sparks among it, what they could read, the G-buffer, and the world for rays.
    memory_barrier(cmd, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                   VK_ACCESS_2_MEMORY_READ_BIT);
    image_barrier(cmd, picture.image, readable, target, readers, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, drawing,
                  VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    const VkRenderingAttachmentInfo color = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = picture.view,
        .imageLayout = target,
        .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    };
    const VkRenderingInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, picture.extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color,
    };
    vkCmdBeginRendering(cmd, &rendering);
    set_viewport_scissor(cmd, picture.extent);
    // Something must be bound even if nothing is mirrored and nobody reads it.
    const VkDescriptorImageInfo mirrored = distance.image ? VkDescriptorImageInfo{.imageView = distance.image->view, .imageLayout = distance.layout}
                                                          : VkDescriptorImageInfo{.imageView = gbuffer.base_metal.view, .imageLayout = readable};
    push(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p, slot, gbuffer, &mirrored, scene.tlas);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p.layout, 0, 1, &scene.textures, 0, nullptr);     // leaves have holes
    if (p.rectangles > 0) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p.flames);
        vkCmdDraw(cmd, 6, p.rectangles, 0, 0);
    }
    if (p.count > 0) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, p.sparks);
        vkCmdDraw(cmd, 6, p.count * p.copies, 0, 0);
    }
    vkCmdEndRendering(cmd);
    image_barrier(cmd, picture.image, target, readable, drawing, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, readers, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    gpu_timer_end(timers, cmd, timer);
}
// book-end: particles-draw
