#include "base/ui.h"

#include "base/display_image.h"
#include "base/log.h"
#include "base/platform.h"
#include "base/ui_light.h"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>
#include <filesystem>

#include <imgui_internal.h>   // the input queue's length, for the self-test

namespace {

// The format of the view the UI draws through, see ui_render.
constexpr VkFormat kUiFormat = kDisplayFormatUi;

void check_result(VkResult result)
{
    if (result != VK_SUCCESS) log_error("ui: a Vulkan call failed (VkResult {})", static_cast<int>(result));
}

}   // namespace

namespace {
constexpr size_t kFaces = static_cast<size_t>(UiFace::kCount);
ImFont* g_faces[kFaces] = {};
constexpr const char* kFaceFiles[kFaces] = {"Rajdhani-Medium", "Rajdhani-SemiBold", "Rajdhani-Bold", "SairaExpanded-ExtraLight", "SairaSemiExpanded-Light", "SairaSemiExpanded-Medium", "SairaSemiExpanded-SemiBold", "Saira-Regular", "Saira-Medium",
                                             "ArchivoExpanded-Medium", "ArchivoSemiExpanded-SemiBold", "ArchivoSemiExpanded-Bold", "ArchivoSemiExpanded-ExtraLight", "Archivo-Thin", "Archivo-Light", "Archivo-Regular", "Archivo-Medium"};
}   // namespace
ImFont* ui_face(UiFace face)
{
    ImFont* const is = g_faces[static_cast<size_t>(face)];
    return is ? is : ImGui::GetFont();
}
UiFaceMeasures ui_face_measures(UiFace face)
{
    if (!g_faces[static_cast<size_t>(face)]) return {};
    return face <= UiFace::Bold ? UiFaceMeasures{1.276f, 0.930f, 0.640f} : face <= UiFace::SairaMedium ? UiFaceMeasures{1.574f, 1.135f, 0.688f} : UiFaceMeasures{1.088f, 0.878f, 0.686f};
}
float ui_face_scale() { return ui_face_measures(UiFace::Medium).size; }
void ui_faces_load(const std::filesystem::path& folder)
{
    for (size_t i = 0; i < kFaces; ++i) {
        const std::filesystem::path file = folder / (std::string(kFaceFiles[i]) + ".ttf");
        std::error_code error;
        g_faces[i] = std::filesystem::exists(file, error) ? ImGui::GetIO().Fonts->AddFontFromFileTTF(path_text(file).c_str(), 24) : nullptr;
        if (!g_faces[i]) log_warn("the letters of '{}' are not there: the displays use others", path_text(file));
    }
}

bool ui_create(Gpu& gpu, GLFWwindow* window, bool with_input, Ui& out)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;   // no imgui.ini: the layout is fixed
    io.LogFilename = nullptr;
    ImGui::StyleColorsDark();
    // The first font stays the default one, for the panel.
    io.Fonts->AddFontDefault();
    ui_faces_load(executable_dir() / "fonts");

    out.with_input = with_input;
    if (with_input) {
        // Chains to the callbacks installed before (ours), so both get events.
        if (!ImGui_ImplGlfw_InitForVulkan(window, true)) {
            log_error("cannot initialise the UI's window backend");
            ImGui::DestroyContext();
            return false;
        }
        // On a high-DPI screen a 13-pixel font is unreadable.
        out.scale = ImGui_ImplGlfw_GetContentScaleForWindow(window);
        ImGuiStyle& style = ImGui::GetStyle();
        style.ScaleAllSizes(out.scale);
        style.FontScaleDpi = out.scale;
    }

    // book-begin: init
    const VkFormat format = kUiFormat;
    ImGui_ImplVulkan_InitInfo info = {};
    info.ApiVersion = VK_API_VERSION_1_4;
    info.Instance = gpu.instance;
    info.PhysicalDevice = gpu.physical;
    info.Device = gpu.device;
    info.QueueFamily = gpu.queue_family;
    info.Queue = gpu.queue;
    info.DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE + 4;   // the backend makes its own pool; 4: pictures of ours, such as ui_backdrop
    // How many frames the backend keeps vertex buffers for before reusing
    // them: one more than can be in flight.
    info.MinImageCount = 2;
    info.ImageCount = kFramesInFlight + 1;
    info.UseDynamicRendering = true;
    info.PipelineInfoMain.PipelineRenderingCreateInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &format,
    };
    info.CheckVkResultFn = check_result;
    if (!ImGui_ImplVulkan_Init(&info)) {
        log_error("cannot initialise the UI's Vulkan backend");
        if (with_input) ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        return false;
    }
    // book-end: init
    ui_light_create(gpu, !with_input);
    out.created = true;
    return true;
}

void ui_destroy(Gpu& gpu, Ui& ui)
{
    if (!ui.created) return;
    vkDeviceWaitIdle(gpu.device);
    ui_light_destroy();
    ImGui_ImplVulkan_Shutdown();
    if (ui.with_input) ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    ui = {};
}

UiLayout ui_layout(VkExtent2D image, glm::vec2 density)
{
    if (!(density.x > 0 && density.y > 0 && density.x < 100 && density.y < 100)) density = glm::vec2(1);    // a window without a size
    return {glm::vec2(image.width, image.height) / density, density};
}

void ui_begin_frame(Ui& ui, VkExtent2D display_extent, float dt)
{
    ImGui_ImplVulkan_NewFrame();
    if (ui.with_input) ImGui_ImplGlfw_NewFrame();

    // The UI covers the image it is drawn into: a window in screenshot mode does not exist, and one that is
    // being resized may already have another size.
    ImGuiIO& io = ImGui::GetIO();
    const UiLayout layout = ui_layout(display_extent, ui.with_input ? glm::vec2(io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y) : glm::vec2(1));
    io.DisplaySize = {layout.size.x, layout.size.y};
    io.DisplayFramebufferScale = {layout.density.x, layout.density.y};
    if (!ui.with_input) io.DeltaTime = dt > 0.0f ? dt : 1.0f / 60.0f;
    ImGui::NewFrame();
    ui_light_begin(display_extent);
}

// book-begin: panel
void ui_begin_panel(Ui& ui, const UiStats& stats)
{
    ImGui::SetNextWindowPos({kPanelX, kPanelY});
    // Fixed for the image tests; in a window as tall as its contents need.
    ImGui::SetNextWindowSize({kPanelWidth * ui.scale, ui.with_input ? 0.0f : kPanelHeight});
    ImGui::Begin("vkplay", nullptr,
                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoSavedSettings);

    ImGui::TextUnformatted(stats.gpu_name.c_str());
    ImGui::Text("%u x %u", stats.extent.width, stats.extent.height);
    ImGui::Text("%.2f ms   %.0f fps", stats.frame_ms, stats.frame_ms > 0.0f ? 1000.0f / stats.frame_ms : 0.0f);
    for (const PassTime& pass : stats.gpu_times) ImGui::Text("GPU %-10s %7.3f ms", pass.name.c_str(), pass.ms);
    // Exactly what --camera takes, so a view found by flying can be
    // reproduced in a screenshot.
    ImGui::Text("--camera %s", stats.camera.c_str());
    ImGui::Text("%s   (F1 hides this)", stats.moving.c_str());
    ImGui::Separator();
}

void ui_end_panel()
{
    ImGui::End();
}
// book-end: panel

glm::vec2 ui_size()
{
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    return {size.x, size.y};
}

void ui_hide_pointer(const Ui& ui)
{
    if (!ui_wants_mouse(ui)) ImGui::SetMouseCursor(ImGuiMouseCursor_None);
}

void ui_page(const Ui& ui, const std::string& title, const std::string& doing)
{
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos({size.x * 0.5f, size.y * 0.5f}, ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::Begin("page", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_AlwaysAutoResize |
                                      ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings);
    ImGui::SetWindowFontScale(1.5f);
    ImGui::TextUnformatted(title.c_str());
    ImGui::SetWindowFontScale(1.0f);
    ImGui::Dummy({1.0f, 6.0f * ui.scale});
    ImGui::TextUnformatted(doing.c_str());
    ImGui::End();
}

// book-begin: render
void ui_render(Ui&, VkCommandBuffer cmd, const DisplayImage& target, GpuTimers* timers)
{
    ImGui::Render();
    ui_light_before(cmd, target, *ImGui::GetDrawData(), timers);

    // A second rendering pass over the finished scene: keep what is there.
    // `view_ui` is an UNORM view of the sRGB display image. Dear ImGui's
    // colours are sRGB values and it blends them as they are; through an
    // sRGB view the GPU would encode them a second time and the UI would
    // come out pale.
    const VkRenderingAttachmentInfo color = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = target.view_ui,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    };
    const VkRenderingInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, target.extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color,
    };
    vkCmdBeginRendering(cmd, &rendering);
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);
    vkCmdEndRendering(cmd);
    ui_light_after(cmd, target, timers);
}
// book-end: render

void ui_cancel_frame()
{
    ImGui::EndFrame();
}

void ui_inject_mouse_move(float x, float y)
{
    ImGui::GetIO().AddMousePosEvent(x, y);
}

int ui_pending_input_events()
{
    return ImGui::GetCurrentContext()->InputEventsQueue.Size;
}

bool ui_wants_mouse(const Ui& ui)
{
    return ui.created && ui.visible && ImGui::GetIO().WantCaptureMouse;
}

bool ui_wants_keyboard(const Ui& ui)
{
    return ui.created && ui.visible && ImGui::GetIO().WantCaptureKeyboard;
}
