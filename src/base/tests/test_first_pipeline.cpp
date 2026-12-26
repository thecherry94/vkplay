// Do shaders come out right when many are translated at once, right after the start? NVIDIA's driver (620.70.06) now and
// then made one whose rays asked for nothing at all, if several threads were the first together (PipelineBatch).
//   test_first_pipeline <path_scene.gltf> [rounds]            as the program does it
//   test_first_pipeline <path_scene.gltf> [rounds] together   all at once, to see how often that goes wrong
// On an RTX 3080 none of 375 starts went wrong the one way, 11 of 180 the other. So 30 starts notice in five cases of six that the repair is gone.
// It takes a new process for each round, for only the first moment counts. Before each the driver's store of shaders is emptied, and then filled with
// what every start leaves there, as on a day on which our shaders have changed. The store must be one of our own: __GL_SHADER_DISK_CACHE_PATH, which
// CMake sets. Without that nothing is emptied, and the test sees little, for then the driver translates nothing.
#include "base/accel.h"
#include "base/compute.h"
#include "base/gpu.h"
#include "base/layouts.h"
#include "base/model.h"
#include "base/pipeline_batch.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

namespace {

// Must match Ray, Result and Push in test_accel_probe.slang.
struct Ray {
    glm::vec4 origin_t_min, direction_t_max;
};
struct Result {
    uint32_t found, instance, triangle, front;
    glm::vec2 bary;
    float t;
    uint32_t blocked;
};
struct Push {
    VkDeviceAddress vertices, indices, instances, materials, rays, results;
    uint32_t count;
};
constexpr uint32_t kShaders = 16, kRays = 64;
constexpr VkBufferUsageFlags kUsage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;

struct Shader {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
};

// Every shader is the same, but the driver must not notice: each has room for another number of constants.
bool make_shaders(Gpu& gpu, VkDescriptorSetLayout textures, VkDescriptorSetLayout world, bool together, std::vector<Shader>& shaders)
{
    const VkDescriptorSetLayout sets[] = {textures, world};
    for (uint32_t i = 0; i < kShaders; ++i) {
        if (!pipeline_layout_create(gpu, sets, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(Push) + 4 * i, shaders[i].layout)) return false;
    }
    const auto make = [&](Shader& s) { return compute_pipeline_create(gpu, "test_accel_probe.spv", "shoot", s.layout, s.pipeline); };
    if (together) {
        std::vector<std::jthread> threads;
        for (Shader& s : shaders) threads.emplace_back([&] { make(s); });
        return true;
    }
    PipelineBatch batch(gpu);
    for (Shader& s : shaders) make(s);
    return batch.finish();
}

// How many of the rays each shader finds something in the way of: with trace_closest and with ray_blocked.
bool shoot(Gpu& gpu, const Shader& s, VkDescriptorSet textures, const Model& model, const VkAccelerationStructureKHR& tlas, const GpuBuffer& rays, const GpuBuffer& results,
           glm::uvec2& hits)
{
    const bool sent = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        const WorldEntry world(0, tlas);
        const Push push = {model.vertices.address, model.indices.address, model.instances.address, model.materials.address, rays.address, results.address, kRays};
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s.pipeline);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s.layout, 0, 1, &textures, 0, nullptr);
        vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, s.layout, 1, 1, &world.entry);
        vkCmdPushConstants(cmd, s.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdDispatch(cmd, 1, 1, 1);
    });
    std::vector<Result> found(kRays);
    if (!sent || !buffer_read(gpu, results, found.data(), kRays * sizeof(Result))) return false;
    hits = {};
    for (const Result& r : found) hits += glm::uvec2(r.found, r.blocked & 1);
    return true;
}

// 0: all is right, 1: a shader is wrong, 2: something else went wrong
int one_start(const char* file, bool together)
{
    Gpu gpu;
    TextureTable table;
    if (!gpu_create({.present = false}, gpu) || !texture_table_create(gpu, table)) return 2;
    constexpr VkDescriptorType kTypes[] = {VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR};
    VkDescriptorSetLayout world = VK_NULL_HANDLE;
    std::vector<Shader> shaders(kShaders);
    if (!push_set_layout_create(gpu, kTypes, VK_SHADER_STAGE_COMPUTE_BIT, world) || !make_shaders(gpu, table.layout, world, together, shaders)) return 2;

    const uint8_t white[4] = {255, 255, 255, 255};
    ModelData data;
    GpuImage image;
    VkSampler sampler = VK_NULL_HANDLE;
    Model model;
    SceneAccel accel;
    GpuBuffer rays, results;
    if (!model_load(file, data, {}) || !sampler_create(gpu, sampler) || !texture_create(gpu, white, 1, 1, image) || texture_table_add(gpu, table, image.view, sampler) != 0 ||
        !model_upload(gpu, data, table, model) || !accel_build(gpu, data, model, accel)) return 2;
    // Straight down onto the room of path_scene.gltf, 8 x 8 of them.
    std::vector<Ray> down;
    for (uint32_t i = 0; i < kRays; ++i) {
        const glm::vec2 place = (glm::vec2(i % 8, i / 8) - 3.5f) / 4.0f;
        down.push_back({glm::vec4(place.x, 20, place.y - 2, 0), glm::vec4(0, -1, 0, 1e9f)});
    }
    if (!buffer_create_with_data(gpu, kUsage, down.data(), down.size() * sizeof(Ray), rays) || !buffer_create(gpu, kRays * sizeof(Result), kUsage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, results)) return 2;
    int wrong = 0;
    for (const Shader& s : shaders) {
        glm::uvec2 hits = {};
        if (!shoot(gpu, s, table.sets[0], model, accel.tlas, rays, results, hits)) return 2;
        if (hits != glm::uvec2(kRays)) {
            std::printf("  shader %d: of %u rays that fall onto the scene %u find it, and for %u it is in the way\n", static_cast<int>(&s - shaders.data()), kRays, hits.x, hits.y);
            wrong = 1;
        }
    }
    std::fflush(stdout);
    std::_Exit(wrong);      // nothing is destroyed one by one: the process ends here
}

// A start that makes nothing of its own.
int empty_start()
{
    Gpu gpu;
    if (!gpu_create({.present = false}, gpu)) return 2;
    const bool ok = PipelineBatch(gpu).finish();
    gpu_destroy(gpu);
    return ok ? 0 : 2;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    const std::string mode = argc > 3 ? argv[3] : "";
    if (mode == "round" || mode == "round-together") return one_start(argv[1], mode == "round-together");
    if (mode == "empty") return empty_start();
    const int rounds = argc > 2 ? std::atoi(argv[2]) : 20;
    // Windows' shell takes the quotes away from a line that begins with one.
    const std::string again = "cd . && \"" + std::string(argv[0]) + "\" \"" + argv[1] + "\" 1 ";
    const char* store = std::getenv("__GL_SHADER_DISK_CACHE_PATH");
    int wrong = 0;
    for (int i = 0; i < rounds; ++i) {
        if (store) {
            std::filesystem::create_directories(store);
            std::filesystem::remove_all(std::filesystem::path(store) / "GLCache");
            if (std::system((again + "empty").c_str()) != 0) return 2;
        }
        wrong += std::system((again + (mode == "together" ? "round-together" : "round")).c_str()) != 0;       // the round has told why
    }
    std::printf("%d of %d starts went wrong\n", wrong, rounds);
    return wrong == 0 ? 0 : 1;
}
