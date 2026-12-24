// What Ray Reconstruction is told of a mirror (cs_through_mirrors in shaders/
// guides.slang), translated to C++ and run without a GPU. A floor below a ceiling,
// one half of it water and the other rough: where the image of the ceiling
// stands and how it moves can be calculated. And only the water may send rays.
#include "base/camera.h"
#include "base/motion.h"
#include "base/tests/denoiser_on_cpu.h"   // CpuGBuffer

#include <cstdio>

extern "C" void cs_through_mirrors(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

int g_failures = 0;
void expect(bool ok, const char* what)
{
    if (!ok && g_failures++ < 20) std::printf("FAIL %s\n", what);
}

constexpr VkExtent2D kSize = {64, 40};
constexpr float kCeiling = 2.5f, kWater = 0.05f, kRough = 0.2f, kNoReflection = 65504;
constexpr glm::vec4 kOwnMotion = {3, -2, 0, 0};       // any: what the rasterizer has left there

CameraState camera_at(glm::vec3 position)
{
    const CameraPose pose = {.position = position, .yaw = 10, .pitch = -30};
    return {camera_view(pose), camera_projection(pose.fov_y, float(kSize.width) / float(kSize.height)), position};
}

glm::vec2 on_screen(const CameraState& camera, glm::dvec3 place)
{
    const glm::dvec4 clip = glm::dmat4(camera.proj) * glm::dmat4(camera.view) * glm::dvec4(place, 1);
    return glm::vec2((glm::dvec2(clip) / clip.w + 1.0) * 0.5 * glm::dvec2(kSize.width, kSize.height));
}

}   // namespace

int main()
{
    const CameraState now = camera_at({0, 1.5f, 0}), before = camera_at({0.05f, 1.45f, 0.1f});
    const ViewRays view = view_rays(now.view, now.proj, now.position, kSize);
    const MotionCamera motion = motion_camera(now, before, kSize);
    CpuGBuffer gbuffer(kSize);
    std::vector<glm::dvec3> floor(gbuffer.depth.pixels.size());
    uint32_t water = 0;
    for (uint32_t y = 0; y < kSize.height; ++y) {
        for (uint32_t x = 0; x < kSize.width; ++x) {
            const size_t i = size_t{y} * kSize.width + x;
            const glm::dvec2 at = (glm::dvec2(x, y) + 0.5) / glm::dvec2(kSize.width, kSize.height) * 2.0 - 1.0;
            const glm::dvec3 ray = glm::dvec3(view.forward) + at.x * glm::dvec3(view.right) + at.y * glm::dvec3(view.down);
            const double metres = -1.5 / ray.y;                     // along the viewing direction; the camera sees nothing but floor
            expect(ray.y < 0, "the camera looks down");
            floor[i] = glm::dvec3(now.position) + metres * ray;
            gbuffer.depth.pixels[i].x = static_cast<float>(view.camera.w / metres);
            gbuffer.normal.pixels[i] = gbuffer.geometric_normal.pixels[i] = {0, 1, 0, 0};       // octahedral: straight up
            const bool left = x < kSize.width / 2;
            gbuffer.rough_occlusion.pixels[i] = {left ? kWater : kRough, 1, 0, 0};
            gbuffer.motion.pixels[i] = kOwnMotion;
            water += left;
        }
    }

    CpuImage unused(kSize), distance(kSize), moved(kSize), depth(kSize);
    uint32_t asked = 0;
    const struct {
        const ViewRays* view;
        uint64_t scene[4];
        const MotionCamera* motion;
        uint64_t ways[6];
        uint32_t mistake, first[2], size[2];
    } push = {&view, {}, &motion, {}, 0, {}, {}};
    const struct {
        float height;
        uint32_t* asked;
    } ceiling = {kCeiling, &asked};
    struct {
        const void* push;
        CpuImage* hdr;
        void* world;
        CpuImage *diffuse, *specular, *normal_roughness, *distance, *motion, *depth, *own_motion, *came, *pane;
        CpuGBufferImages gbuffer;
        const void* ceiling;
    } globals = {&push, &unused, nullptr, &unused, &unused, &unused, &distance, &moved, &depth, &gbuffer.motion, &unused, &unused, CpuGBufferImages(gbuffer), &ceiling};
    CpuGroups all = {{0, 0, 0}, {kSize.width / 8, kSize.height / 8, 1}};
    cs_through_mirrors(&all, nullptr, &globals);

    for (size_t i = 0; i < floor.size(); ++i) {
        const glm::vec2 told = moved.pixels[i];
        if (gbuffer.rough_occlusion.pixels[i].x > 0.1f) {
            expect(told == glm::vec2(kOwnMotion) && distance.pixels[i].x == kNoReflection, "a rough floor moves as itself and mirrors nothing");
            expect(std::abs(depth.pixels[i].x / gbuffer.depth.pixels[i].x - 1) < 1e-5f, "a rough floor stands where it is");
            continue;
        }
        // The ceiling stands below the floor as high as above it.
        const glm::dvec3 eye = now.position, along = glm::normalize(floor[i] - eye);
        const double way = kCeiling / -along.y, there = glm::length(floor[i] - eye) + way;
        const glm::dvec3 image = eye + there * along;
        expect(std::abs(image.y + kCeiling) < 1e-4, "the test knows its own world");
        expect(std::abs(distance.pixels[i].x / way - 1) < 1e-3, "how far away the ceiling is");
        const double wanted = view.camera.w / glm::dot(image - eye, glm::dvec3(view.ahead));
        expect(std::abs(depth.pixels[i].x / wanted - 1) < 1e-3, "how deep in the water the ceiling stands");
        expect(glm::length(told - (on_screen(before, image) - on_screen(now, image))) < 0.02f, "how its image moves");
    }
    std::printf("%u pixels of water, %u rays\n", water, asked);
    expect(asked == water, "one ray for each pixel of water, and none for the rest");
    expect(CpuImage::faults == 0, "nothing outside of the pictures is read");
    if (g_failures == 0) std::printf("a mirror is told as what it shows\n");
    return g_failures == 0 ? 0 : 1;
}
