// A scene that takes the controls itself (Scene::drives), in the real frame loop without a window: its view arrives as it is, also upside down,
// a shift of everything is not a movement, and what it draws over the picture is in the screenshot.
//   test_drive <folder for the picture>
#include "base/app.h"
#include "base/image_io.h"
#include "base/options.h"
#include "base/scene.h"

#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int g_failures = 0;
void expect(bool ok, const char* what)
{
    if (ok) return;
    std::printf("FAIL %s\n", what);
    ++g_failures;
}

constexpr glm::vec3 kShift = {2048, 0, -1024};
constexpr uint32_t kShiftedIn = 2, kCutIn = 4;

struct Driven final : Scene {
    uint32_t frame = 0;
    bool held = false;
    glm::vec3 place = {100, 5, 40};
    std::vector<SceneFrame> seen;
    std::vector<SceneView> given;

    bool create(Gpu&, const SceneInit&) override { return true; }
    void destroy(Gpu&) override {}
    bool drives() const override { return true; }
    SceneView drive(const Controls& controls, float dt) override
    {
        held = held || controls.held.any() || controls.pressed.any();
        place += glm::vec3(0.5f, 0, -1) * (dt * 60);
        SceneView v;
        if (frame == kShiftedIn) place += kShift, v.shifted = kShift;
        v.cut = frame == kCutIn;
        v.position = place;
        v.fov_y = 50;
        // On its back, nose down, and rolled: no yaw and pitch say this.
        const glm::mat4 turned = glm::rotate(glm::mat4(1), 2.5f, glm::normalize(glm::vec3(1, 0.3f, -0.8f)));
        v.view = glm::transpose(turned) * glm::translate(glm::mat4(1), -place);
        given.push_back(v);
        ++frame;
        return v;
    }
    void hud(glm::vec2 size) override
    {
        ImGui::GetForegroundDrawList()->AddRectFilled({size.x / 2 - 20, size.y / 2 - 20}, {size.x / 2 + 20, size.y / 2 + 20}, IM_COL32(0, 255, 0, 255));
    }
    bool draw(const SceneFrame& f) override
    {
        seen.push_back(f);
        const VkRenderingAttachmentInfo color = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .imageView = f.target,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = {.color = {{0, 0, 1, 1}}}};
        const VkRenderingInfo rendering = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, f.extent}, .layerCount = 1,
            .colorAttachmentCount = 1, .pColorAttachments = &color};
        vkCmdBeginRendering(f.cmd, &rendering);
        vkCmdEndRendering(f.cmd);
        return true;
    }
};

bool alike(const glm::mat4& a, const glm::mat4& b, float by)
{
    for (int i = 0; i < 4; ++i) {
        if (glm::length(a[i] - b[i]) > by) return false;
    }
    return true;
}

}   // namespace

int main(int argc, char** argv)
{
    Options options;
    options.width = 320, options.height = 200;
    options.frames = 6;
    options.screenshot_path = std::string(argc > 1 ? argv[1] : ".") + "/drive.png";
    options.validate = true;
    options.camera = "1,2,3,4,5";       // has no say
    Driven scene;
    expect(app_run(options, scene) == 0, "it runs, and validation has nothing to say");
    expect(scene.seen.size() == 6, "six frames");
    if (g_failures) return 1;

    expect(!scene.held, "nobody holds a key where there is no window");
    for (size_t i = 0; i < scene.seen.size(); ++i) {
        const SceneFrame& f = scene.seen[i];
        expect(f.view == scene.given[i].view && f.camera_position == scene.given[i].position, "the view is the scene's own");
        expect(std::abs(f.proj[1][1] + 1 / std::tan(glm::radians(25.0f))) < 1e-5f, "and so is its width");
        expect(f.cut == (i == 0 || i == kCutIn), "a cut where the scene says so, and in the first frame");
        if (f.cut) {
            expect(f.previous.position == f.camera_position && f.previous.view == f.view, "after a cut there is nothing before");
            continue;
        }
        const glm::vec3 moved = f.camera_position - f.previous.position;
        expect(glm::length(moved - glm::vec3(0.5f, 0, -1)) < 1e-3f, "it has moved by one step, also where everything was shifted");
        expect(alike(glm::translate(f.previous.view, f.previous.position), glm::mat4(glm::mat3(f.previous.view)), 1e-3f), "the view before belongs to the place before");
    }

    uint32_t width = 0, height = 0;
    std::vector<uint8_t> pixels;
    expect(read_image(options.screenshot_path, width, height, pixels) && width == 320 && height == 200, "there is a picture");
    if (g_failures) return 1;
    const auto pixel = [&](uint32_t x, uint32_t y) { return &pixels[(y * width + x) * 4]; };
    expect(pixel(160, 100)[1] > 200 && pixel(160, 100)[2] < 50, "what the scene writes over the picture is in it");
    expect(pixel(20, 20)[2] > 200 && pixel(20, 20)[1] < 50, "and nothing else, no panel either");
    if (g_failures == 0) std::printf("all well\n");
    return g_failures ? 1 : 0;
}
