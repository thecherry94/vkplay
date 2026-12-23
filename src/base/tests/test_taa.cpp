// Tests the temporal anti-aliasing on a small world that is worked out here
// in double precision: patterned ground and wall, a post in front, sky.
// Every frame's colours, depths and motion vectors are exact, so what is
// wrong in the result is the fault of the filter.
//   test_taa --cpu      without a GPU: the shader translated to C++ (in debug
//                       builds without most of the deliberate mistakes)
//   test_taa [gpu]      base/taa.h as the renderer uses it
// Every deliberate mistake must be noticed by the test it is listed with.
#include "base/buffer.h"
#include "base/camera.h"
#include "base/motion.h"
#include "base/taa.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/picture_error.h"
#include "base/tonemap.h"
#include "base/vk_util.h"

#include <glm/glm.hpp>
#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <thread>
#include <vector>

extern "C" void compare_arrays(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void resolve_arrays(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr VkExtent2D kOutput = {168, 95};
constexpr uint32_t kTile = 16;
constexpr uint32_t kThreads = 4;
int g_failures = 0;

void expect(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        ++g_failures;
    }
}

void in_parallel(const std::function<void(uint32_t)>& part)
{
    std::vector<std::thread> threads;
    for (uint32_t i = 0; i < kThreads; ++i) threads.emplace_back(part, i);
    for (std::thread& t : threads) t.join();
}

// ---- The world ------------------------------------------------------------------
struct Seen {
    glm::dvec3 color;
    double distance;        // along the viewing direction; 0 = sky
    bool post = false;      // the one thing that can move by itself
};

struct Camera {
    glm::dvec3 position, right, up, forward;
    double tan_x, tan_y;
};

Camera camera_of(const CameraPose& pose, VkExtent2D extent)
{
    const double yaw = double(pose.yaw) * kPi / 180, pitch = double(pose.pitch) * kPi / 180;
    Camera c;
    c.position = pose.position;
    c.right = {std::cos(yaw), 0, -std::sin(yaw)};
    c.forward = {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    c.up = glm::cross(c.right, c.forward);
    c.tan_y = std::tan(double(pose.fov_y) * kPi / 360);
    c.tan_x = c.tan_y * extent.width / extent.height;
    return c;
}

// A shadow on the ground, half a metre wide: where its right edge is. What
// throws it is out of view, and no motion vector tells of it.
constexpr double kNoShadow = 1e9;
double g_shadow = kNoShadow;

double shadow_on(glm::dvec3 ground)
{
    const double inside = std::min({g_shadow - ground.x, ground.x - g_shadow + 0.5, ground.z + 2.5, 0.2 - ground.z});   // metres
    return 1 - 0.4 * std::clamp(inside / 0.02 + 0.5, 0.0, 1.0);
}

// Waves that fade out where they are finer than a pixel, as a texture's mip
// levels do. `footprint`: size of a pixel on the surface.
double waves(double u, double v, double period, double footprint)
{
    return std::sin(2 * kPi * u / period) * std::sin(2 * kPi * v / period) * std::exp(-6 * std::pow(footprint / period, 2));
}

// What lies in direction c.forward + x * tan_x * right - y * tan_y * up.
// `post`: how far the post has been moved.
Seen look(const Camera& c, double x, double y, double pixel_size, glm::dvec3 post = {})
{
    const glm::dvec3 ray = c.forward + c.right * (x * c.tan_x) - c.up * (y * c.tan_y);
    Seen seen = {glm::mix(glm::dvec3(0.5, 0.6, 0.8), glm::dvec3(0.15, 0.3, 0.7), std::clamp(glm::normalize(ray).y * 2, 0.0, 1.0)), 0};
    double nearest = 1e30;
    const auto nearer = [&](double t) { return t > 0.1 && t < nearest; };
    // The ground, y = 0.
    if (const double t = -c.position.y / ray.y; nearer(t)) {
        const glm::dvec3 p = c.position + ray * t;
        const double footprint = t * pixel_size / std::max(std::abs(glm::normalize(ray).y), 0.02);
        nearest = t;
        const double v = 0.3 + 0.2 * waves(p.x, p.z, 0.8, footprint) + 0.09 * waves(p.x, p.z, 0.11, footprint);
        seen = {glm::dvec3(v, v * 0.95, v * 0.8) * shadow_on(p), t};
    }
    // A wall at z = -6, 2.5 m high, hard-edged squares.
    if (const double t = (-6 - c.position.z) / ray.z; nearer(t)) {
        const glm::dvec3 p = c.position + ray * t;
        if (p.y < 2.5 && std::abs(p.x) < 5) {
            nearest = t;
            const bool light = (static_cast<int>(std::floor(p.x / 0.3) + std::floor(p.y / 0.3)) & 1) != 0;
            seen = {light ? glm::dvec3(0.7, 0.68, 0.6) : glm::dvec3(0.12, 0.2, 0.15), t};
        }
    }
    // A post, 16 cm wide, 3 m high, leaning a little.
    if (const double t = (-1.5 + post.z - c.position.z) / ray.z; nearer(t)) {
        const glm::dvec3 p = c.position + ray * t - post;
        if (std::abs(p.x - 0.25 - 0.1 * p.y) < 0.08 && p.y < 3 && p.y > 0) {
            nearest = t;
            // Striped where it moves by itself: on one colour nobody sees a picture lag behind.
            const double stripes = post == glm::dvec3(0) ? 1 : 1 + 0.6 * waves(p.y, 0.05, 0.2, t * pixel_size);
            seen = {glm::dvec3(0.9, 0.35, 0.05) * stripes, t, true};
        }
    }
    return seen;
}

double pixel_angle(const Camera& c, VkExtent2D extent) { return 2 * c.tan_y / extent.height; }

// Many samples per pixel, averaged with the renderer's own filter.
Picture reference(const CameraPose& pose, glm::dvec3 post = {})
{
    const Camera c = camera_of(pose, kOutput);
    const double size = pixel_angle(c, kOutput);
    constexpr int kGrid = 13;   // each way, over 3 x 3 pixels
    Picture out = {kOutput.width, kOutput.height, std::vector<glm::dvec3>(size_t{kOutput.width} * kOutput.height)};
    in_parallel([&](uint32_t part) {
        for (uint32_t y = kOutput.height * part / kThreads; y < kOutput.height * (part + 1) / kThreads; ++y) {
            for (uint32_t x = 0; x < kOutput.width; ++x) {
                glm::dvec3 sum(0);
                double weight = 0;
                for (int i = 0; i < kGrid * kGrid; ++i) {
                    const double dx = ((i % kGrid + 0.5) / kGrid - 0.5) * 3, dy = ((i / kGrid + 0.5) / kGrid - 0.5) * 3;
                    const double w = sample_weight(dx, dy);
                    sum += w * to_average(look(c, (x + 0.5 + dx) / kOutput.width * 2 - 1, (y + 0.5 + dy) / kOutput.height * 2 - 1, size, post).color);
                    weight += w;
                }
                out.at(x, y) = from_average(sum / weight);
            }
        }
    });
    return out;
}

// One sample per pixel: what there is without anti-aliasing.
Picture plain(const CameraPose& pose, glm::dvec3 post = {})
{
    const Camera c = camera_of(pose, kOutput);
    Picture out = {kOutput.width, kOutput.height, {}};
    for (uint32_t y = 0; y < kOutput.height; ++y) {
        for (uint32_t x = 0; x < kOutput.width; ++x) {
            out.pixels.push_back(look(c, (x + 0.5) / kOutput.width * 2 - 1, (y + 0.5) / kOutput.height * 2 - 1, pixel_angle(c, kOutput), post).color);
        }
    }
    return out;
}

// ---- One frame's inputs -----------------------------------------------------------
struct Frame {
    std::vector<glm::vec4> color;
    std::vector<float> depth;
    std::vector<glm::vec2> motion;
    std::vector<glm::vec4> came;        // GBuffer::moved; empty: nothing moves by itself
    glm::vec2 jitter = {};
    glm::vec4 previous_depth_terms = {};
    glm::vec3 previous_ahead = {};
    float exposure = 1.0f;
    bool reset = false;
};

glm::vec4 as_half(glm::vec4 v) { return glm::unpackHalf4x16(glm::packHalf4x16(v)); }

// Where the post is now and was before; nothing: it does not move.
struct PostMoves {
    glm::dvec3 now, before;
};

double noise(uint32_t x, uint32_t y, uint64_t frame)
{
    uint32_t h = x * 73856093u ^ y * 19349663u ^ static_cast<uint32_t>(frame) * 83492791u;
    h = (h ^ h >> 16) * 0x45d9f3bu;
    h = (h ^ h >> 16) * 0x45d9f3bu;
    return ((h ^ h >> 16) & 0xffff) / 65535.0;
}

Frame render(const CameraPose& now, const CameraPose& before, VkExtent2D size, uint64_t since_cut, bool mip_bias = true,
             const PostMoves* post = nullptr)
{
    const float scale = float(size.width) / float(kOutput.width), aspect = float(kOutput.width) / float(kOutput.height);
    Frame f;
    f.jitter = jitter_at(since_cut, scale);
    f.reset = since_cut == 0;
    const Camera c = camera_of(now, kOutput), d = camera_of(before, kOutput);
    const glm::dvec3 moved = c.position - d.position;
    // Texture detail as the output needs it: the mip bias.
    const double detail = pixel_angle(c, mip_bias ? kOutput : size);
    for (uint32_t y = 0; y < size.height; ++y) {
        for (uint32_t x = 0; x < size.width; ++x) {
            const double sx = (x + 0.5 - double(f.jitter.x)) / size.width * 2 - 1, sy = (y + 0.5 - double(f.jitter.y)) / size.height * 2 - 1;
            const Seen seen = look(c, sx, sy, detail, post ? post->now : glm::dvec3(0));
            const glm::dvec3 came = post && seen.post ? post->now - post->before : glm::dvec3(0);
            if (post) f.came.push_back(as_half(glm::vec4(glm::vec3(came), seen.post ? 1 : 0)));
            // The post is noisy, as path-traced light is: there only earlier frames can help.
            const double grain = post && seen.post ? 1 + 0.8 * (noise(x, y, since_cut) - 0.5) : 1;
            f.color.push_back(as_half(glm::vec4(glm::vec3(seen.color * grain), 1)));
            f.depth.push_back(seen.distance > 0 ? float(0.1 / seen.distance) : 0.0f);
            const glm::dvec3 ray = c.forward + c.right * (sx * c.tan_x) - c.up * (sy * c.tan_y);
            const glm::dvec3 then = seen.distance > 0 ? ray * seen.distance + moved - came : ray;
            const double z = glm::dot(then, d.forward);
            const glm::dvec2 was = {glm::dot(then, d.right) / z / d.tan_x, -glm::dot(then, d.up) / z / d.tan_y};
            const glm::vec2 motion = glm::vec2((was - glm::dvec2(sx, sy)) * 0.5 * glm::dvec2(size.width, size.height));
            f.motion.push_back(glm::unpackHalf2x16(glm::packHalf2x16(motion)));
        }
    }
    const CameraState now_state = {camera_view(now), camera_projection(now.fov_y, aspect), now.position};
    const CameraState before_state = {camera_view(before), camera_projection(before.fov_y, aspect), before.position};
    const MotionCamera motion = motion_camera(now_state, before_state, size);
    const ViewRays view = view_rays(now_state.view, jittered_projection(now_state.proj, f.jitter, size), now.position, size);
    f.previous_depth_terms = previous_depth_terms(motion, view);
    f.previous_ahead = previous_depth_of_moved(motion, view);
    return f;
}

// ---- The filter, on either processor -------------------------------------------------
class Filter {
public:
    virtual ~Filter() = default;
    // out: colour; w is not used.
    virtual bool frame(const Frame& in, std::vector<glm::vec4>& out) = 0;
};

// What an image of B10G11R11 keeps: exponents like a 16-bit float's, but 6 or
// 5 bits of the number itself, and the rest is cut off. A mean over frames that
// is kept that way comes out some per cent too small, so this is not left out.
float short_float(float x, int bits)
{
    const int kept = 0xffff << (10 - bits) & 0xffff;
    return glm::unpackHalf1x16(static_cast<glm::uint16>(glm::packHalf1x16(cut_to_half(x)) & kept));
}

class CpuFilter final : public Filter {
public:
    CpuFilter(VkExtent2D render, VkExtent2D output, uint32_t mistake) : render_(render), output_(output), mistake_(mistake)
    {
        // Rubbish that must never be used.
        history_.assign(size_t{output.width} * output.height, glm::vec4(777));
        depth_.assign(size_t{render.width} * render.height, 777.0f);
        change_.assign(depth_.size(), glm::vec4(777));
        previous_change_ = change_;
    }
    bool frame(const Frame& in, std::vector<glm::vec4>& out) override
    {
        out.assign(history_.size(), glm::vec4(0));
        uint32_t faults[kThreads] = {};
        struct Push {
            const glm::vec4* color;
            const float* depth;
            const glm::vec2* motion;
            const float* previous_depth;
            const glm::vec4* history;
            glm::vec4* results;
            uint32_t* faults;
            const glm::vec4* came;
            glm::vec4* change;
            const glm::vec4* previous_change;
            glm::uvec4 size;
            glm::vec4 jitter, terms;
            float exposure;
            uint32_t has_history, mistake, things_move;
            glm::vec4 previous_ahead;
        } push = {in.color.data(), in.depth.data(), in.motion.data(), depth_.data(), history_.data(), out.data(), nullptr, in.came.data(),
                  change_.data(), previous_change_.data(),
                  {render_.width, render_.height, output_.width, output_.height}, {in.jitter, jitter_}, in.previous_depth_terms,
                  in.exposure, !fresh_ && !in.reset, mistake_, !in.came.empty(), glm::vec4(in.previous_ahead, 0)};
        const auto pass = [&](void (*shader)(CpuGroups*, void*, void*), VkExtent2D size) {
            const uint32_t rows = (size.height + 7) / 8;
            in_parallel([&](uint32_t part) {
                Push mine = push;
                mine.faults = &faults[part];
                void* globals[] = {&mine};
                CpuGroups groups = {{0, rows * part / kThreads, 0}, {(size.width + 7) / 8, rows * (part + 1) / kThreads, 1}};
                if (groups.first[1] < groups.end[1]) shader(&groups, nullptr, globals);
            });
        };
        if (push.things_move) pass(compare_arrays, render_);
        for (glm::vec4& v : change_) v = {short_float(v.x, 6), short_float(v.y, 6), short_float(v.z, 5), 0};
        pass(resolve_arrays, output_);
        previous_change_.swap(change_);
        for (glm::vec4& v : out) v = {cut_to_half(v.x), cut_to_half(v.y), cut_to_half(v.z), cut_to_half(v.w)};
        history_ = out;
        depth_ = in.depth;
        jitter_ = in.jitter;
        fresh_ = false;
        expect(faults[0] + faults[1] + faults[2] + faults[3] == 0, "nothing outside a picture is read");
        return true;
    }

private:
    VkExtent2D render_, output_;
    uint32_t mistake_;
    std::vector<glm::vec4> history_, change_, previous_change_;
    std::vector<float> depth_;
    glm::vec2 jitter_ = {};
    bool fresh_ = true;
};

class GpuFilter final : public Filter {
public:
    GpuFilter(Gpu& gpu, VkExtent2D render, VkExtent2D output, uint32_t mistake) : gpu_(gpu), render_(render), output_(output)
    {
        const VkImageUsageFlags input = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        const VkDeviceSize pixels = VkDeviceSize{render.width} * render.height, out = VkDeviceSize{output.width} * output.height;
        ok_ = taa_create(gpu, taa_) && taa_resize(gpu, render, output, taa_) &&
              image_create(gpu, {.extent = render, .format = kHdrFormat, .usage = input}, color_) &&
              image_create(gpu, {.extent = render, .format = VK_FORMAT_D32_SFLOAT, .usage = input, .aspect = VK_IMAGE_ASPECT_DEPTH_BIT}, depth_) &&
              image_create(gpu, {.extent = render, .format = VK_FORMAT_R16G16_SFLOAT, .usage = input}, motion_) &&
              image_create(gpu, {.extent = render, .format = VK_FORMAT_R16G16B16A16_SFLOAT, .usage = input}, came_) &&
              image_create(gpu, {.extent = output, .format = kHdrFormat, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT}, result_) &&
              buffer_create(gpu, pixels * 24, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, staging_) &&
              buffer_create(gpu, out * 8, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, read_back_);
        taa_.mistake = mistake;
    }
    ~GpuFilter() override
    {
        vkDeviceWaitIdle(gpu_.device);
        taa_destroy(gpu_, taa_);
        for (GpuImage* image : {&color_, &depth_, &motion_, &came_, &result_}) image_destroy(gpu_, *image);
        for (GpuBuffer* buffer : {&staging_, &read_back_}) buffer_destroy(gpu_, *buffer);
    }
    bool frame(const Frame& in, std::vector<glm::vec4>& out) override
    {
        if (!ok_) return false;
        const size_t pixels = in.color.size();
        std::vector<uint8_t> bytes(pixels * 24);   // colour, then depth, then motion, then how far things have come
        for (size_t i = 0; i < pixels; ++i) {
            const uint64_t color = glm::packHalf4x16(in.color[i]);
            const uint32_t motion = glm::packHalf2x16(in.motion[i]);
            std::memcpy(&bytes[i * 8], &color, 8);
            std::memcpy(&bytes[pixels * 8 + i * 4], &in.depth[i], 4);
            std::memcpy(&bytes[pixels * 12 + i * 4], &motion, 4);
            const uint64_t came = in.came.empty() ? 0 : glm::packHalf4x16(in.came[i]);
            std::memcpy(&bytes[pixels * 16 + i * 8], &came, 8);
        }
        std::vector<uint64_t> halves(size_t{output_.width} * output_.height);
        const auto transfer = VK_PIPELINE_STAGE_2_COPY_BIT;
        const auto compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
        const bool ran = buffer_write(gpu_, staging_, bytes.data(), bytes.size()) && gpu_run_commands(gpu_, [&](VkCommandBuffer cmd) {
            const struct {
                const GpuImage& image;
                VkImageAspectFlags aspect;
                VkDeviceSize offset;
            } inputs[] = {{color_, VK_IMAGE_ASPECT_COLOR_BIT, 0}, {depth_, VK_IMAGE_ASPECT_DEPTH_BIT, pixels * 8},
                          {motion_, VK_IMAGE_ASPECT_COLOR_BIT, pixels * 12}, {came_, VK_IMAGE_ASPECT_COLOR_BIT, pixels * 16}};
            for (const auto& input : inputs) {
                image_barrier(cmd, input.image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, compute, 0,
                              transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT, input.aspect);
                const VkBufferImageCopy region = {.bufferOffset = input.offset, .imageSubresource = {input.aspect, 0, 0, 1},
                                                  .imageExtent = {render_.width, render_.height, 1}};
                vkCmdCopyBufferToImage(cmd, staging_.buffer, input.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
                image_barrier(cmd, input.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                              transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT, compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, input.aspect);
            }
            image_barrier(cmd, result_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, transfer, 0, compute,
                          VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
            taa_evaluate(taa_,
                         {.cmd = cmd, .color = &color_, .depth = &depth_, .motion = &motion_, .output = &result_, .jitter = in.jitter,
                          .exposure = std::log2(in.exposure), .reset = in.reset, .dt = 1 / 60.0f},
                         in.previous_depth_terms, {in.came.empty() ? nullptr : &came_, in.previous_ahead});
            image_barrier(cmd, result_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, compute,
                          VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, transfer, VK_ACCESS_2_TRANSFER_READ_BIT);
            const VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                                              .imageExtent = {output_.width, output_.height, 1}};
            vkCmdCopyImageToBuffer(cmd, result_.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, read_back_.buffer, 1, &region);
            // buffer_read copies from here.
            const VkMemoryBarrier2 written = {
                .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, .srcStageMask = transfer, .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
                .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT};
            const VkDependencyInfo dependency = {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &written};
            vkCmdPipelineBarrier2(cmd, &dependency);
        }) && buffer_read(gpu_, read_back_, halves.data(), halves.size() * 8);
        out.clear();
        for (uint64_t h : halves) out.push_back(glm::unpackHalf4x16(h));
        return ran;
    }

private:
    Gpu& gpu_;
    VkExtent2D render_, output_;
    Taa taa_;
    GpuImage color_, depth_, motion_, came_, result_;
    GpuBuffer staging_, read_back_;
    bool ok_ = false;
};

Gpu* g_gpu = nullptr;   // null: on the CPU

std::unique_ptr<Filter> make_filter(VkExtent2D render, VkExtent2D output, uint32_t mistake)
{
    if (g_gpu) return std::make_unique<GpuFilter>(*g_gpu, render, output, mistake);
    return std::make_unique<CpuFilter>(render, output, mistake);
}

VkExtent2D scaled(float scale)
{
    return {static_cast<uint32_t>(std::lround(float(kOutput.width) * scale)), static_cast<uint32_t>(std::lround(float(kOutput.height) * scale))};
}

// ---- Tests -----------------------------------------------------------------------------
const CameraPose kStart = {.position = {0, 1.2f, 1.5f}, .yaw = 4, .pitch = -8};
constexpr uint32_t kCutKept = 43, kJitterInMotion = 41, kNoMipBias = 47;   // made in model_scene.cpp; imitated here

using PostPath = std::function<glm::dvec3(uint32_t)>;
constexpr uint32_t kWrongWay = 108;                                        // made in model.slang; imitated here

// Renders `frames` frames along a path and returns the last. `post`: where the
// post is in each; nothing: it stands still.
Picture sequence(float scale, uint32_t frames, const std::function<CameraPose(uint32_t)>& path, uint32_t mistake,
                 uint32_t cut_at = 0xffffffff, const PostPath& post = nullptr)
{
    const VkExtent2D size = scaled(scale);
    const std::unique_ptr<Filter> filter = make_filter(size, kOutput, mistake);
    std::vector<glm::vec4> out;
    glm::vec2 previous_jitter = {};
    uint64_t since_cut = 0;
    bool ok = true;
    for (uint32_t i = 0; ok && i < frames; ++i, ++since_cut) {
        const bool cut = i == 0 || i == cut_at;
        if (cut) since_cut = 0;
        const PostMoves moves = post ? PostMoves{post(i), post(cut ? i : i - 1)} : PostMoves{};
        Frame f = render(path(i), path(cut ? i : i - 1), size, since_cut, mistake != kNoMipBias, post ? &moves : nullptr);
        if (mistake == kWrongWay) {
            const PostMoves other = {moves.now, 2.0 * moves.now - moves.before};
            f.motion = render(path(i), path(cut ? i : i - 1), size, since_cut, true, &other).motion;
        }
        if (mistake == kCutKept) f.reset = i == 0;
        if (mistake == kJitterInMotion) {
            for (glm::vec2& m : f.motion) m += (cut ? glm::vec2(0) : previous_jitter) - f.jitter;
        }
        previous_jitter = f.jitter;
        ok = filter->frame(f, out);
    }
    expect(ok, "the filter runs");
    Picture picture = {kOutput.width, kOutput.height, {}};
    for (const glm::vec4& v : out) picture.pixels.push_back(glm::vec3(v));
    if (!ok) picture.pixels.assign(size_t{kOutput.width} * kOutput.height, glm::dvec3(0));
    return picture;
}

struct Judgement {
    bool ok;
    PictureError error, without;
    double loss;
};

struct Limits {
    double rms;       // as a share of the error without anti-aliasing
    double loss;      // steps of 255 by which any tile may be worse than without
};

Judgement judge(const Picture& picture, const Picture& wanted, const Picture& without, Limits limits)
{
    Judgement j;
    j.error = picture_error(picture, wanted, kTile);
    j.without = picture_error(without, wanted, kTile);
    j.loss = worst_loss(j.error, j.without);
    j.ok = j.error.rms < limits.rms * j.without.rms && j.loss < limits.loss;
    return j;
}

// Runs a case as it should be, then with each mistake that it must notice.
void check(const char* name, float scale, uint32_t frames, const std::function<CameraPose(uint32_t)>& path, Limits limits,
           std::vector<uint32_t> mistakes, const PostPath& post = nullptr)
{
#ifndef NDEBUG
    // Not optimised, the translated shader takes minutes for all of them.
    if (!g_gpu) mistakes.clear();
#endif
    mistakes.insert(mistakes.begin(), 0);
    const glm::dvec3 at_last = post ? post(frames - 1) : glm::dvec3(0);
    const Picture wanted = reference(path(frames - 1), at_last), without = plain(path(frames - 1), at_last);
    for (uint32_t mistake : mistakes) {
        const Judgement j = judge(sequence(scale, frames, path, mistake, 0xffffffff, post), wanted, without, limits);
        std::printf("  %-22s scale %.2f  mistake %2u  error %6.2f (without %5.2f), worst tile %6.2f, worse than without by %6.2f  %s\n",
                    name, scale, mistake, j.error.rms, j.without.rms, j.error.worst_tile, j.loss, j.ok ? "fine" : "WRONG");
        if (mistake == 0) expect(j.ok, "the picture is close to one with many samples per pixel");
        else expect(!j.ok, "the mistake is noticed");
    }
}

// On the post itself, away from its edges: as calm as many frames together,
// or as noisy as one?
void a_moving_thing_keeps_its_past(const CameraPose& pose, uint32_t frames, const PostPath& post)
{
    const glm::dvec3 at_last = post(frames - 1);
    const Picture wanted = reference(pose, at_last);
    const Camera c = camera_of(pose, kOutput);
    const auto is_post = [&](int x, int y) { return look(c, (x + 0.5) / kOutput.width * 2 - 1, (y + 0.5) / kOutput.height * 2 - 1, 1, at_last).post; };
    for (const uint32_t mistake : {0u, 105u}) {
        const Picture picture = sequence(1.0f, frames, [&](uint32_t) { return pose; }, mistake, 0xffffffff, post);
        double sum = 0;
        int count = 0;
        for (int y = 3; y < int(kOutput.height) - 3; ++y) {
            for (int x = 3; x < int(kOutput.width) - 3; ++x) {
                if (!is_post(x - 3, y) || !is_post(x + 3, y) || !is_post(x, y - 3) || !is_post(x, y + 3)) continue;
                const double off = picture.pixels[size_t{kOutput.width} * y + x].r / wanted.pixels[size_t{kOutput.width} * y + x].r - 1;
                sum += off * off;
                ++count;
            }
        }
        const double error = std::sqrt(sum / std::max(count, 1));
        std::printf("  inside the receding post, mistake %3u: %d pixels, off by %.1f %%\n", mistake, count, 100 * error);
        expect(count > 100, "the post is wide enough to judge");
        if (mistake == 0) expect(error < 0.08, "a thing that recedes keeps its past");
        else expect(error > 0.1, "without its own movement it is taken for something new in every frame");
    }
}

// Mirror images are softened by 16 looks aside, new in every frame. One in 16
// meets a lamp here, by chance: half of the light in the mean, and far more
// noise than a wavering patch.
void light_by_chance(Frame& f, VkExtent2D size, uint32_t frame)
{
    for (uint32_t y = 0; y < size.height; ++y) {
        for (uint32_t x = 0; x < size.width; ++x) {
            int met = 0;
            for (uint32_t look = 0; look < 16; ++look) met += noise(x * 16 + look, y, frame) < 1 / 16.0;
            glm::vec4& c = f.color[size_t{y} * size.width + x];
            c = as_half(glm::vec4(glm::vec3(c) * (0.5f + 0.5f * float(met)), 1));
        }
    }
}

// A shadow comes and goes at 1 m/s over ground that stands still. Its light
// must be right soon after: compared where it has been for 3 to 15 frames,
// and where it has been gone for as long.
void a_shadow_keeps_up(const CameraPose& pose, float scale, bool noisy = false)
{
    constexpr uint32_t kFrames = 48;
    const auto edge = [](uint32_t i) { return -0.45 + i / 60.0; };
    const Camera c = camera_of(pose, kOutput);
    for (const uint32_t mistake : {0u, 105u}) {
        const VkExtent2D size = scaled(scale);
        const std::unique_ptr<Filter> filter = make_filter(size, kOutput, mistake);
        std::vector<glm::vec4> out;
        const PostMoves stays = {glm::dvec3(0), glm::dvec3(0)};      // but something does move
        for (uint32_t i = 0; i < kFrames; ++i) {
            g_shadow = edge(i);
            Frame f = render(pose, pose, size, i, true, &stays);
            if (noisy) light_by_chance(f, size, i);
            expect(filter->frame(f, out), "the filter runs");
        }
        const Picture wanted = reference(pose);
        g_shadow = kNoShadow;
        for (const bool comes : {true, false}) {
            double sum = 0, right = 0;
            int count = 0;
            for (uint32_t y = 0; y < kOutput.height; ++y) {
                for (uint32_t x = 0; x < kOutput.width; ++x) {
                    const glm::dvec3 ray = c.forward + c.right * (((x + 0.5) / kOutput.width * 2 - 1) * c.tan_x) - c.up * (((y + 0.5) / kOutput.height * 2 - 1) * c.tan_y);
                    const glm::dvec3 p = c.position - ray * (c.position.y / ray.y);
                    const double frames = (edge(kFrames - 1) - (comes ? 0 : 0.5) - p.x) * 60;      // since the edge went by
                    if (ray.y >= 0 || p.z < -2.4 || p.z > 0.1 || frames < 3 || frames > 15) continue;
                    sum += double(out[size_t{y} * kOutput.width + x].g);
                    right += wanted.at(x, y).g;
                    ++count;
                }
            }
            const double off = sum / right - 1;
            std::printf("  a shadow %s%s, scale %.2f, mistake %3u: %d pixels, light off by %+.1f %%\n", comes ? "comes" : "goes ", noisy ? " in noise" : "",
                        scale, mistake, count, 100 * off);
            expect(count > 100, "there is enough to judge");
            // Light that varies by half its size hides a shadow for a few frames more.
            if (mistake == 0) expect(std::abs(off) < (noisy ? 0.18 : scale == 1 ? 0.05 : 0.1), "a shadow is as dark as it should be soon after it came, and gone soon after it went");
            else expect(std::abs(off) > (noisy ? 0.25 : 0.15), "without a word about movement it lags behind");
        }
    }
}

// Filtered path-traced light still wavers a little, in patches. That is no
// shadow: the old picture must go on calming it.
void wavering_light_is_calmed()
{
    double left[2] = {};
    for (const bool others_move : {false, true}) {
        const std::unique_ptr<Filter> filter = make_filter(kOutput, kOutput, 0);
        std::vector<glm::vec4> out, last;
        const PostMoves stays = {glm::dvec3(0), glm::dvec3(0)};
        double sum = 0, pixels = 0;
        for (uint32_t i = 0; i < 48; ++i) {
            Frame f = render(kStart, kStart, kOutput, i);
            if (others_move) f.came.assign(f.color.size(), glm::vec4(0));
            for (uint32_t y = 0; y < kOutput.height; ++y) {
                for (uint32_t x = 0; x < kOutput.width; ++x) {
                    const float wave = 1 + 0.08f * float(noise(x / 6, y / 6, i) - 0.5);      // +-4 %
                    glm::vec4& c = f.color[size_t{y} * kOutput.width + x];
                    c = as_half(glm::vec4(glm::vec3(c) * wave, 1));
                }
            }
            expect(filter->frame(f, out), "the filter runs");
            if (i >= 32) {
                for (size_t k = 0; k < out.size(); ++k) sum += std::pow(double(out[k].g / last[k].g) - 1, 2), pixels += 1;
            }
            last = out;
        }
        left[others_move] = 100 * std::sqrt(sum / pixels);
    }
    std::printf("  light that wavers by 4 %% either way: %.2f %% from frame to frame, %.2f %% if something moves elsewhere\n", left[0], left[1]);
    expect(left[1] < 1.7 * left[0], "wavering light is calmed when something moves, too");      // 2.3 % come in
}

// That noise must be calmed no less when something moves elsewhere. Judged in
// blocks of 8 x 8 pixels, whose noise is what a person sees crawl.
void lamps_met_by_chance_are_calmed(const CameraPose& pose, glm::vec3 step, float scale)
{
    double left[3] = {};
    const VkExtent2D size = scaled(scale);
    const uint32_t across = kOutput.width / 8, down = kOutput.height / 8;
    for (int run = 0; run < 3; ++run) {
        const bool others_move = run > 0;
        const std::unique_ptr<Filter> filter = make_filter(size, kOutput, run == 2 ? 176 : 0);
        const PostMoves stays = {glm::dvec3(0), glm::dvec3(0)};
        std::vector<glm::vec4> out, quiet_out;
        const std::unique_ptr<Filter> quiet = make_filter(size, kOutput, 0);
        std::vector<double> last(size_t{across} * down);
        double sum = 0, blocks = 0;
        CameraPose now = pose, before = pose;
        for (uint32_t i = 0; i < 64; ++i) {
            Frame f = render(now, before, size, i, true, others_move ? &stays : nullptr);
            expect(quiet->frame(f, quiet_out), "the filter runs");
            light_by_chance(f, size, i);
            expect(filter->frame(f, out), "the filter runs");
            // What the noise adds to the picture, and how that changes from frame to frame.
            for (uint32_t b = 0; b < last.size(); ++b) {
                double with = 0, without = 0;
                for (uint32_t k = 0; k < 64; ++k) {
                    const size_t at = size_t{b / across * 8 + k / 8} * kOutput.width + b % across * 8 + k % 8;
                    with += double(out[at].g), without += double(quiet_out[at].g);
                }
                const double off = with / without - 1;
                if (i >= 40) sum += (off - last[b]) * (off - last[b]), blocks += 1;
                last[b] = off;
            }
            before = now;
            now.position += step;
        }
        left[run] = 100 * std::sqrt(sum / blocks);
    }
    std::printf("  lamps met by chance%s, scale %.2f: blocks change by %.2f %% from frame to frame, %.2f %% if something moves elsewhere, %.2f %% with mistake 176\n",
                step == glm::vec3(0) ? "" : ", walking", scale, left[0], left[1], left[2]);
    // Not quite as calm: whoever keeps an eye open for shadows is fooled now
    // and then. 2.2 to 3.2 times on the CPU and on an RTX 2000 Ada, 6.6 to 12
    // times with the mistake.
    expect(left[1] < 4.5 * left[0], "noise is no change of light, even if something moves elsewhere");
    expect(left[2] > 5.5 * left[0], "and it shows if it is taken for one");
}

void a_cut_is_a_fresh_start()
{
    CameraPose other = kStart;
    other.position += glm::vec3(0.4f, 0.1f, -0.3f);
    other.yaw += 11;
    for (float scale : {1.0f, 0.5f}) {
        const auto jump = [&](uint32_t i) { return i < 7 ? kStart : other; };
        const Picture fresh = sequence(scale, 5, [&](uint32_t) { return other; }, 0);
        const Picture cut = sequence(scale, 12, jump, 0, 7), kept = sequence(scale, 12, jump, kCutKept, 7);
        const auto same = [&](const Picture& p) { return p.pixels == fresh.pixels; };
        expect(same(cut), "five frames after a cut, the picture is that of a fresh start, bit for bit");
        expect(!same(kept), "history kept after a cut is noticed");
    }
}

// Light that is the same everywhere must stay exactly that, wherever the
// camera goes: the weights add up to 1.
void even_light_stays_even()
{
    for (float exposure : {0.01f, 1.0f, 50.0f}) {
        const std::unique_ptr<Filter> filter = make_filter(scaled(0.5f), kOutput, 0);
        std::vector<glm::vec4> out;
        const glm::vec4 light = {0.7f, 0.2f, 30.0f, 1};
        for (uint32_t i = 0; i < 12; ++i) {
            CameraPose now = kStart, before = kStart;
            now.yaw += 0.4f * float(i);
            before.yaw += 0.4f * (float(i) - 1);
            Frame f = render(now, before, scaled(0.5f), i);
            f.exposure = exposure;
            for (glm::vec4& c : f.color) c = light;
            expect(filter->frame(f, out), "the filter runs");
        }
        double worst = 0;
        for (const glm::vec4& c : out) {
            for (int k = 0; k < 3; ++k) worst = std::max(worst, std::abs(double(c[k]) / double(light[k]) - 1));
        }
        std::printf("  even light, exposure %5.2f: worst error %.3f %%\n", exposure, worst * 100);
        // A few steps of a 16-bit float (0.1 %), for the brightest in blue.
        expect(worst < 0.004, "even light stays even");
    }
}

// The mean of many slightly different pictures is their mean, and not a
// little less: a GPU that cuts off what a 16-bit float cannot hold does so
// in every frame.
void a_long_mean_keeps_the_light()
{
    const std::unique_ptr<Filter> filter = make_filter(kOutput, kOutput, 0);
    std::vector<glm::vec4> out;
    const glm::vec3 light = {0.7f, 0.2f, 3.0f};
    Frame f = render(kStart, kStart, kOutput, 1);       // where things are; what they look like comes from chance
    uint32_t random = 1;
    for (uint32_t i = 0; i < 200; ++i) {
        f.reset = i == 0;
        for (glm::vec4& c : f.color) {
            random = random * 1664525u + 1013904223u;
            c = as_half(glm::vec4(light * (0.95f + 0.1f * float(random >> 16) / 65535.0f), 1));
        }
        expect(filter->frame(f, out), "the filter runs");
    }
    glm::dvec3 mean(0);
    for (const glm::vec4& c : out) mean += glm::dvec3(c) / double(out.size());
    const glm::dvec3 off = (mean / glm::dvec3(light) - 1.0) * 100.0;
    std::printf("  200 frames of light that flickers by 5 %%: %+.2f %+.2f %+.2f %% off\n", off.r, off.g, off.b);
    for (int k = 0; k < 3; ++k) expect(std::abs(off[k]) < 0.2, "a long mean keeps the light");
}

void broken_numbers_do_not_spread()
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    const std::unique_ptr<Filter> filter = make_filter(scaled(0.5f), kOutput, 0);
    std::vector<glm::vec4> out;
    const auto all_plain = [&] {
        for (const glm::vec4& c : out) {
            for (int k = 0; k < 3; ++k) {
                if (!(c[k] >= 0 && c[k] <= 65504)) return false;
            }
        }
        return true;
    };
    bool plain_numbers = true;
    for (uint32_t i = 0; i < 40; ++i) {
        Frame f = render(kStart, kStart, scaled(0.5f), i);
        if (i >= 2 && i < 8) {
            for (size_t k = 0; k < f.color.size(); k += 7) {
                f.color[k] = std::vector<glm::vec4>{{nan, 0.5f, 0.5f, 1}, {inf, 1, 1, 1}, {-3, 0.2f, -inf, 1}, {65504, 65504, 65504, 1}}[k / 7 % 4];
            }
            for (size_t k = 0; k < f.motion.size(); k += 11) {
                f.motion[k] = std::vector<glm::vec2>{{nan, 0}, {inf, -inf}, {60000, -60000}, {0, nan}}[k / 11 % 4];
            }
        }
        expect(filter->frame(f, out), "the filter runs");
        plain_numbers = plain_numbers && all_plain();
    }
    expect(plain_numbers, "no NaN, no infinity, nothing negative comes out");
    Picture picture = {kOutput.width, kOutput.height, {}};
    for (const glm::vec4& v : out) picture.pixels.push_back(glm::vec3(v));
    const Judgement j = judge(picture, reference(kStart), plain(kStart), {0.6, 3});
    std::printf("  32 frames after broken numbers: error %.2f (without %.2f)\n", j.error.rms, j.without.rms);
    expect(j.ok, "and the picture recovers");
}

// One pixel is 5000 times as bright as the rest for a single frame.
void a_glint_does_not_blind()
{
    for (uint32_t mistake : {0u, 48u}) {
        const std::unique_ptr<Filter> filter = make_filter(kOutput, kOutput, mistake);
        std::vector<glm::vec4> out;
        double brightest = 0;
        for (uint32_t i = 0; i < 24; ++i) {
            Frame f = render(kStart, kStart, kOutput, i);
            for (glm::vec4& c : f.color) c = {0.2f, 0.2f, 0.2f, 1};
            if (i == 16) f.color[size_t{50} * kOutput.width + 50] = {1000, 1000, 1000, 1};
            expect(filter->frame(f, out), "the filter runs");
            if (i >= 16) {
                for (const glm::vec4& c : out) brightest = std::max(brightest, double(c.g));
            }
        }
        std::printf("  a glint of 1000 on 0.2, mistake %2u: brightest pixel %.3f\n", mistake, brightest);
        expect(mistake == 0 ? brightest < 0.3 : brightest > 1, "a single glint hardly shows, unless plain light is averaged");
    }
}

void odd_sizes_work()
{
    for (const VkExtent2D output : {VkExtent2D{1, 1}, VkExtent2D{2, 9}, VkExtent2D{17, 1}}) {
        for (const VkExtent2D size : {VkExtent2D{1, 1}, output}) {
            const std::unique_ptr<Filter> filter = make_filter(size, output, 0);
            std::vector<glm::vec4> out;
            for (uint32_t i = 0; i < 5; ++i) {
                Frame f = render(kStart, kStart, size, i);
                f.jitter = jitter_at(i, 0.5f);
                for (glm::vec4& c : f.color) c = {0.5f, 0.5f, 0.5f, 1};
                for (glm::vec2& m : f.motion) m = {0.3f, -0.2f};
                expect(filter->frame(f, out), "the filter runs");
            }
            for (const glm::vec4& c : out) expect(std::abs(c.g - 0.5f) < 0.01f, "tiny pictures work");
        }
    }
}

void run_all()
{
    a_long_mean_keeps_the_light();
    // A camera that stands still sees more with every frame.
    const auto still = [](uint32_t) { return kStart; };
    check("still", 1.0f, 64, still, {0.3, 1}, {41, 44});   // 45 needs an enlarged picture
    check("still", 2 / 3.f, 64, still, {0.3, 2}, {44, 45});
    check("still", 0.5f, 96, still, {0.35, 3}, {41, 44, 45, 47});
    // One that moves must take the picture along. Every point of the ground
    // moves another way.
    const auto walk = [](uint32_t i) {
        CameraPose p = kStart;
        p.position += glm::vec3(0.006f, 0.001f, -0.011f) * float(i);
        p.yaw += 0.31f * float(i);
        return p;
    };
    check("walking", 1.0f, 40, walk, {0.75, 4}, {40, 41});
    check("walking", 0.5f, 40, walk, {1.0, 8}, {40, 41});
    // Sideways past the post: it uncovers the wall behind it.
    const auto strafe = [](uint32_t i) {
        CameraPose p = kStart;
        p.position.x += 0.035f * float(i) - 0.4f;
        return p;
    };
    check("past the post", 1.0f, 24, strafe, {0.85, 6}, {42});
    check("past the post", 0.5f, 24, strafe, {1.0, 12}, {});   // 42 does little more harm here than half the samples do

    // The camera stands still and the post moves: past it, and away from it by
    // 3 % of its distance per frame.
    CameraPose close = kStart;
    close.fov_y = 40;
    close.yaw = -5;
    const auto near_post = [&](uint32_t) { return close; };
    const auto aside = [](uint32_t i) { return glm::dvec3(0.03 * i - 0.5, 0, 0.001); };
    const auto away = [](uint32_t i) { return glm::dvec3(0.001, 0, 3 - 2 * std::pow(1.03, double(i))); };
    // At full size light_changed repairs most of what 108 does.
    check("the post slides", 1.0f, 24, near_post, {0.5, 5}, {}, aside);
    check("the post slides", 0.5f, 24, near_post, {0.6, 6}, {108}, aside);
    check("the post recedes", 1.0f, 16, near_post, {0.4, 5}, {}, away);
    check("the post recedes", 0.5f, 16, near_post, {0.6, 9}, {108}, away);
    close.fov_y = 20;
    a_moving_thing_keeps_its_past(close, 16, away);

    // What stands still stays as smooth when something moves elsewhere.
    const auto stays = [](uint32_t) { return glm::dvec3(0); };
    check("still, others move", 1.0f, 64, still, {0.3, 1}, {}, stays);
    check("still, others move", 0.5f, 96, still, {0.35, 3}, {}, stays);
    a_shadow_keeps_up(kStart, 1.0f);
    a_shadow_keeps_up(kStart, 0.5f);
    a_shadow_keeps_up(kStart, 1.0f, true);
    a_shadow_keeps_up(kStart, 0.5f, true);
    wavering_light_is_calmed();
    lamps_met_by_chance_are_calmed(kStart, {}, 1.0f);
    lamps_met_by_chance_are_calmed(kStart, {}, 0.5f);
    lamps_met_by_chance_are_calmed(kStart, {0.006f, 0, 0}, 1.0f);

    a_cut_is_a_fresh_start();
    even_light_stays_even();
    broken_numbers_do_not_spread();
    a_glint_does_not_blind();
    odd_sizes_work();
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc > 1 && std::strcmp(argv[1], "--cpu") == 0) {
        run_all();
    } else {
        Gpu gpu;
        if (!gpu_create({.validate = true, .validate_required = true, .present = false, .selector = argc > 1 ? argv[1] : ""}, gpu)) {
            return 1;
        }
        g_gpu = &gpu;
        run_all();
        gpu_destroy(gpu);
        if (validation_error_count() > 0) ++g_failures;
    }
    if (g_failures == 0) std::printf("all anti-aliasing tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
