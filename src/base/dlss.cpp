#include "base/dlss.h"

#include "base/log.h"
#include "base/platform.h"

#include <algorithm>
#include <filesystem>

// book-begin: signs
// What DLSS wants, and what we have.
//
// Motion. DLSS Programming Guide 3.6: the vector "maps a pixel from the
// current frame to its position in the previous frame. That is, when the
// motion vector for the pixel is added to the pixel's current location, the
// result is the location the pixel occupied in the previous frame". Unit:
// pixels at render resolution, [0,0] in the upper left corner.
//     dlss = previous - current,  x right, y down, render pixels
//     ours = previous - current,  x right, y down, render pixels
// so the scale is +1 on both axes. Ours has no jitter in it, therefore the
// flag MVJittered stays off.
//
// Jitter. Guide 3.7.3: render pixels, -0.5..0.5, "the jitter applied to the
// projection matrix", in "the same co-ordinate and direction system as motion
// vectors". What the guide leaves open is whether the *picture* or the
// *sampling point* moves by it. NVIDIA's own renderer (Donut, View.cpp and
// DLSS-VK.cpp) hands its pixel offset o to DLSS as it is, after building
//     ndc.x += 2 * o.x / width,   ndc.y += -2 * o.y / height   (y up)
// into the projection: the picture moves by o to the right and down.
//     ours: the picture moves by j, x right, y down
// so the jitter is passed on unchanged as well.
//
// The trap is the guide's own example, ProjectionMatrix.M[2][0] += jitter.x:
// it moves the picture to the right only when clip w = +z. Our cameras look
// along -z (w = -z), where the same line moves it to the left.
DlssOffsets dlss_offsets(glm::vec2 jitter)
{
    return {.jitter = jitter, .motion_scale = {1.0f, 1.0f}};
}
// book-end: signs

#if !VKPLAY_HAS_DLSS

std::unique_ptr<Upscaler> dlss_create(Gpu&, std::string& why_not, bool)
{
    why_not = "not in this build (VKPLAY_DLSS is off, or the SDK could not be downloaded)";
    return nullptr;
}

std::vector<std::string> dlss_instance_extensions()
{
    return {};
}

std::vector<std::string> dlss_device_extensions(VkInstance, VkPhysicalDevice)
{
    return {};
}

#else

// These headers use Vulkan's types without including them; dlss.h has.
#include <nvsdk_ngx_helpers_vk.h>

namespace {

constexpr uint32_t kNvidia = 0x10DE;

// NGX wants to know who is asking. NVIDIA hands out application numbers for
// released games; everyone else names a "project" by a GUID of their own
// (guide 5.2.1). This one was made up for vkplay.
constexpr const char* kProjectId = "6d1f7c52-3b0e-4c8a-9e47-5a2b8c90d3f1";
constexpr const char* kEngineVersion = "1.0";

std::string result_text(NVSDK_NGX_Result result)
{
    std::string text;
    if (const wchar_t* wide = GetNGXResultAsString(result)) {
        for (; *wide; ++wide) text += *wide < 128 ? static_cast<char>(*wide) : '?';
    }
    return std::format("{} (0x{:08x})", text, static_cast<uint32_t>(result));
}

void NVSDK_CONV on_ngx_message(const char* message, NVSDK_NGX_Logging_Level, NVSDK_NGX_Feature)
{
    std::string_view text = message ? message : "";
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.remove_suffix(1);
    if (!text.empty()) log_info("NGX: {}", text);
}

// What NGX is told at every entrance. It keeps pointers into this.
struct Common {
    // Where NGX may write. With the callback below it writes no log files,
    // but it refuses to start without a folder it could write to. Our logs
    // go into the working directory as well.
    std::wstring data_folder;
    std::wstring library_folder = executable_dir().wstring();
    const wchar_t* folders[1] = {library_folder.c_str()};
    NVSDK_NGX_FeatureCommonInfo info = {};
    NVSDK_NGX_FeatureDiscoveryInfo discovery = {};

    Common()
    {
        std::error_code ec;
        const std::filesystem::path here = std::filesystem::current_path(ec);
        data_folder = (ec ? executable_dir() : here).wstring();
        info.PathListInfo = {.Path = folders, .Length = 1};
        info.LoggingInfo = {
            .LoggingCallback = on_ngx_message,
            .MinimumLoggingLevel = NVSDK_NGX_LOGGING_LEVEL_OFF,
            .DisableOtherLoggingSinks = true,   // no files, no console window
        };
        discovery.SDKVersion = NVSDK_NGX_Version_API;
        discovery.FeatureID = NVSDK_NGX_Feature_SuperSampling;
        discovery.Identifier.IdentifierType = NVSDK_NGX_Application_Identifier_Type_Project_Id;
        discovery.Identifier.v.ProjectDesc = {
            .ProjectId = kProjectId,
            .EngineType = NVSDK_NGX_ENGINE_TYPE_CUSTOM,
            .EngineVersion = kEngineVersion,
        };
        discovery.ApplicationDataPath = data_folder.c_str();
        discovery.FeatureInfo = &info;
    }
    Common(const Common&) = delete;
    Common& operator=(const Common&) = delete;
};

Common& common()
{
    static Common instance;
    return instance;
}

bool library_present()
{
    std::error_code ec;
    return std::filesystem::is_regular_file(executable_dir() / VKPLAY_DLSS_FILE, ec);
}

std::vector<std::string> usable_names(const VkExtensionProperties* extensions, uint32_t count)
{
    std::vector<std::string> names;
    for (uint32_t i = 0; i < count; ++i) {
        const std::string name = extensions[i].extensionName;
        // The predecessor of a feature that is part of Vulkan 1.2 and that we
        // switch on there. Enabling both is forbidden
        // (VUID-VkDeviceCreateInfo-pNext-04748), and nothing is lost.
        if (name != VK_EXT_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME) names.push_back(name);
    }
    return names;
}

NVSDK_NGX_PerfQuality_Value ngx_quality(UpscalerQuality quality)
{
    switch (quality) {
    case UpscalerQuality::Dlaa: return NVSDK_NGX_PerfQuality_Value_DLAA;
    case UpscalerQuality::Quality: return NVSDK_NGX_PerfQuality_Value_MaxQuality;
    case UpscalerQuality::Balanced: return NVSDK_NGX_PerfQuality_Value_Balanced;
    case UpscalerQuality::Performance: return NVSDK_NGX_PerfQuality_Value_MaxPerf;
    case UpscalerQuality::UltraPerformance: return NVSDK_NGX_PerfQuality_Value_UltraPerformance;
    }
    return NVSDK_NGX_PerfQuality_Value_MaxQuality;
}

NVSDK_NGX_Resource_VK resource(const GpuImage& image, VkImageAspectFlags aspect, bool writable)
{
    return NVSDK_NGX_Create_ImageView_Resource_VK(image.view, image.image, {aspect, 0, 1, 0, 1}, image.format,
                                                  image.extent.width, image.extent.height, writable);
}

// In which pipeline stage NGX does its work is not documented, so this waits
// for everything. At a place where the whole picture is finished anyway that
// costs next to nothing.
void wait_for_everything(VkCommandBuffer cmd)
{
    const VkMemoryBarrier2 barrier = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
    };
    const VkDependencyInfo dependency = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .memoryBarrierCount = 1,
        .pMemoryBarriers = &barrier,
    };
    vkCmdPipelineBarrier2(cmd, &dependency);
}

bool same(VkExtent2D a, VkExtent2D b)
{
    return a.width == b.width && a.height == b.height;
}

class Dlss final : public Upscaler {
public:
    explicit Dlss(Gpu& gpu) : gpu_(gpu) {}
    ~Dlss() override;
    bool start(std::string& why_not, bool verbose);

    VkExtent2D render_size(VkExtent2D output, UpscalerQuality quality) override;
    bool resize(VkExtent2D render, VkExtent2D output, UpscalerQuality quality) override;
    bool evaluate(const UpscalerInputs& in) override;

private:
    void release_feature();

    Gpu& gpu_;
    bool started_ = false;
    NVSDK_NGX_Parameter* capabilities_ = nullptr;   // filled in by NGX: what there is, and the size query
    NVSDK_NGX_Parameter* parameters_ = nullptr;     // ours, for creating and evaluating
    NVSDK_NGX_Handle* feature_ = nullptr;
    VkExtent2D render_ = {}, output_ = {};
    UpscalerQuality quality_ = UpscalerQuality::Quality;
    bool fresh_ = true;           // no frame seen since the feature was created
    bool failure_logged_ = false;
};

// book-begin: availability
bool Dlss::start(std::string& why_not, bool verbose)
{
    VkPhysicalDeviceProperties properties = {};
    vkGetPhysicalDeviceProperties(gpu_.physical, &properties);
    if (properties.vendorID != kNvidia) {
        why_not = std::format("needs an NVIDIA RTX GPU, this is {}", properties.deviceName);
        return false;
    }
    if (!library_present()) {
        why_not = std::format("{} is missing next to the program", VKPLAY_DLSS_FILE);
        return false;
    }
    if (!gpu_.dlss_extensions) {
        why_not = "the device was created without the extensions DLSS needs (GpuDesc::dlss, or an old driver)";
        return false;
    }

    const ValidationOrigin origin("NGX start");
    Common& shared = common();
    shared.info.LoggingInfo.MinimumLoggingLevel = verbose ? NVSDK_NGX_LOGGING_LEVEL_ON : NVSDK_NGX_LOGGING_LEVEL_OFF;

    // Answers without starting anything. When it has no answer, starting
    // will tell.
    NVSDK_NGX_FeatureRequirement requirement = {};
    if (NVSDK_NGX_VULKAN_GetFeatureRequirements(gpu_.instance, gpu_.physical, &shared.discovery, &requirement) ==
        NVSDK_NGX_Result_Success) {
        const uint32_t lacking = static_cast<uint32_t>(requirement.FeatureSupported);
        if (lacking & NVSDK_NGX_FeatureSupportResult_AdapterUnsupported) {
            why_not = std::format("{} has no DLSS (an RTX GPU is needed)", properties.deviceName);
            return false;
        }
        if (lacking & NVSDK_NGX_FeatureSupportResult_DriverVersionUnsupported) {
            why_not = "the NVIDIA driver is too old";
            return false;
        }
        if (lacking & NVSDK_NGX_FeatureSupportResult_OSVersionBelowMinimumSupported) {
            requirement.MinOSVersion[sizeof(requirement.MinOSVersion) - 1] = '\0';
            why_not = std::format("the operating system is too old (at least {})", requirement.MinOSVersion);
            return false;
        }
    }

    NVSDK_NGX_Result result = NVSDK_NGX_VULKAN_Init_with_ProjectID(
        kProjectId, NVSDK_NGX_ENGINE_TYPE_CUSTOM, kEngineVersion, shared.data_folder.c_str(), gpu_.instance,
        gpu_.physical, gpu_.device, vkGetInstanceProcAddr, vkGetDeviceProcAddr, &shared.info, NVSDK_NGX_Version_API);
    if (result != NVSDK_NGX_Result_Success) {
        why_not = std::format("NGX does not start: {}", result_text(result));
        return false;
    }
    started_ = true;

    result = NVSDK_NGX_VULKAN_GetCapabilityParameters(&capabilities_);
    if (result == NVSDK_NGX_Result_Success) result = NVSDK_NGX_VULKAN_AllocateParameters(&parameters_);
    if (result != NVSDK_NGX_Result_Success) {
        why_not = std::format("NGX gives no parameters: {}", result_text(result));
        return false;
    }

    int needs_driver = 0, available = 0;
    unsigned int major = 0, minor = 0;
    capabilities_->Get(NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver, &needs_driver);
    if (needs_driver) {
        capabilities_->Get(NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMajor, &major);
        capabilities_->Get(NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMinor, &minor);
        why_not = std::format("the NVIDIA driver is too old, DLSS needs {}.{} or newer", major, minor);
        return false;
    }
    result = capabilities_->Get(NVSDK_NGX_Parameter_SuperSampling_Available, &available);
    if (result != NVSDK_NGX_Result_Success || !available) {
        int reason = static_cast<int>(NVSDK_NGX_Result_Fail);
        capabilities_->Get(NVSDK_NGX_Parameter_SuperSampling_FeatureInitResult, &reason);
        why_not = std::format("NGX refuses it on this system: {}", result_text(static_cast<NVSDK_NGX_Result>(reason)));
        return false;
    }
    return true;
}
// book-end: availability

// book-begin: shutdown
// In this order: nothing may still be running on the GPU, then the feature,
// the parameter lists, NGX itself; and all of it before the Vulkan device.
Dlss::~Dlss()
{
    const ValidationOrigin origin("NGX shutdown");
    release_feature();
    if (parameters_) NVSDK_NGX_VULKAN_DestroyParameters(parameters_);
    if (capabilities_) NVSDK_NGX_VULKAN_DestroyParameters(capabilities_);
    if (started_) NVSDK_NGX_VULKAN_Shutdown1(gpu_.device);
}

void Dlss::release_feature()
{
    if (!feature_) return;
    vkDeviceWaitIdle(gpu_.device);
    NVSDK_NGX_VULKAN_ReleaseFeature(feature_);
    feature_ = nullptr;
}
// book-end: shutdown

VkExtent2D Dlss::render_size(VkExtent2D output, UpscalerQuality quality)
{
    // The query is a function pointer in the parameter list. (The SDK's
    // wrapper for it is in a header that needs Direct3D's as well.)
    void* pointer = nullptr;
    capabilities_->Get(NVSDK_NGX_Parameter_DLSSOptimalSettingsCallback, &pointer);
    if (!pointer) return {};
    capabilities_->Set(NVSDK_NGX_Parameter_Width, output.width);
    capabilities_->Set(NVSDK_NGX_Parameter_Height, output.height);
    capabilities_->Set(NVSDK_NGX_Parameter_PerfQualityValue, static_cast<int>(ngx_quality(quality)));
    capabilities_->Set(NVSDK_NGX_Parameter_RTXValue, 0);
    const auto query = reinterpret_cast<PFN_NVSDK_NGX_DLSS_GetOptimalSettingsCallback>(pointer);
    unsigned int width = 0, height = 0;
    if (query(capabilities_) != NVSDK_NGX_Result_Success ||
        capabilities_->Get(NVSDK_NGX_Parameter_OutWidth, &width) != NVSDK_NGX_Result_Success ||
        capabilities_->Get(NVSDK_NGX_Parameter_OutHeight, &height) != NVSDK_NGX_Result_Success) {
        return {};
    }
    // Zero: this mode is not offered.
    if (width == 0 || height == 0 || width > output.width || height > output.height) return {};
    return {width, height};
}

// book-begin: create-feature
bool Dlss::resize(VkExtent2D render, VkExtent2D output, UpscalerQuality quality)
{
    if (feature_ && same(render, render_) && same(output, output_) && quality == quality_) return true;
    const ValidationOrigin origin("NGX create");
    release_feature();
    fresh_ = true;
    failure_logged_ = false;
    // Guide 5.3, "Limitation".
    if (output.width < 64 || output.height < 32) {
        log_error("DLSS: {}x{} is too small to upscale to", output.width, output.height);
        return false;
    }

    // IsHDR: linear light without an upper limit. MVLowRes: the motion image
    // has render size. DepthInverted: 1 is near, 0 is far (that ours never
    // reaches a far plane needs no flag).
    //
    // AutoExposure: DLSS measures the brightness itself. Our exposure, a
    // number of stops, could be handed over as a 1x1 image instead, but only
    // the presets J and K read one (guide 3.9); the defaults of the two
    // fastest modes are M and L. This way all modes behave alike.
    NVSDK_NGX_DLSS_Create_Params info = {
        .Feature = {.InWidth = render.width,
                    .InHeight = render.height,
                    .InTargetWidth = output.width,
                    .InTargetHeight = output.height,
                    .InPerfQualityValue = ngx_quality(quality)},
        .InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_IsHDR | NVSDK_NGX_DLSS_Feature_Flags_MVLowRes |
                                NVSDK_NGX_DLSS_Feature_Flags_DepthInverted | NVSDK_NGX_DLSS_Feature_Flags_AutoExposure,
    };
    NVSDK_NGX_Result result = NVSDK_NGX_Result_Fail;
    const bool submitted = gpu_run_commands(gpu_, [&](VkCommandBuffer cmd) {
        result = NGX_VULKAN_CREATE_DLSS_EXT1(gpu_.device, cmd, 1, 1, &feature_, parameters_, &info);
    });
    if (result != NVSDK_NGX_Result_Success || !submitted) {
        log_error("DLSS: cannot be set up for {}x{} to {}x{}: {}", render.width, render.height, output.width,
                  output.height, submitted ? result_text(result) : "the commands were not submitted");
        if (result == NVSDK_NGX_Result_Success) release_feature();
        feature_ = nullptr;
        return false;
    }
    render_ = render;
    output_ = output;
    quality_ = quality;
    log_info("DLSS: {}, {}x{} to {}x{}", upscaler_quality_name(quality), render.width, render.height, output.width,
             output.height);
    return true;
}
// book-end: create-feature

// book-begin: evaluate
bool Dlss::evaluate(const UpscalerInputs& in)
{
    if (!feature_ || !in.color || !in.depth || !in.motion || !in.output || !same(in.color->extent, render_) ||
        !same(in.depth->extent, render_) || !same(in.motion->extent, render_) || !same(in.output->extent, output_)) {
        if (!failure_logged_) log_error("DLSS: not set up for these images (call resize first)");
        failure_logged_ = true;
        return false;
    }
    const ValidationOrigin origin("NGX evaluate");
    NVSDK_NGX_Resource_VK color = resource(*in.color, VK_IMAGE_ASPECT_COLOR_BIT, false);
    NVSDK_NGX_Resource_VK depth = resource(*in.depth, VK_IMAGE_ASPECT_DEPTH_BIT, false);
    NVSDK_NGX_Resource_VK motion = resource(*in.motion, VK_IMAGE_ASPECT_COLOR_BIT, false);
    NVSDK_NGX_Resource_VK output = resource(*in.output, VK_IMAGE_ASPECT_COLOR_BIT, true);
    const DlssOffsets offsets = dlss_offsets(in.jitter);

    NVSDK_NGX_VK_DLSS_Eval_Params info = {};
    info.Feature.pInColor = &color;
    info.Feature.pInOutput = &output;
    info.pInDepth = &depth;
    info.pInMotionVectors = &motion;
    info.InJitterOffsetX = offsets.jitter.x;
    info.InJitterOffsetY = offsets.jitter.y;
    info.InMVScaleX = offsets.motion_scale.x;
    info.InMVScaleY = offsets.motion_scale.y;
    info.InRenderSubrectDimensions = {render_.width, render_.height};
    info.InReset = in.reset || fresh_ ? 1 : 0;
    info.InFrameTimeDeltaInMsec = in.dt * 1000.0f;

    wait_for_everything(in.cmd);
    const NVSDK_NGX_Result result = NGX_VULKAN_EVALUATE_DLSS_EXT(in.cmd, feature_, parameters_, &info);
    wait_for_everything(in.cmd);
    if (result != NVSDK_NGX_Result_Success) {
        if (!failure_logged_) log_error("DLSS: {}", result_text(result));   // once, not every frame
        failure_logged_ = true;
        return false;
    }
    fresh_ = false;
    return true;
}
// book-end: evaluate

}   // namespace

std::unique_ptr<Upscaler> dlss_create(Gpu& gpu, std::string& why_not, bool verbose)
{
    auto dlss = std::make_unique<Dlss>(gpu);
    if (!dlss->start(why_not, verbose)) return nullptr;
    return dlss;
}

std::vector<std::string> dlss_instance_extensions()
{
    // Without the library there will be no DLSS, so nothing is asked for.
    if (!library_present()) return {};
    uint32_t count = 0;
    VkExtensionProperties* extensions = nullptr;
    if (NVSDK_NGX_VULKAN_GetFeatureInstanceExtensionRequirements(&common().discovery, &count, &extensions) !=
            NVSDK_NGX_Result_Success ||
        !extensions) {
        return {};   // everything NGX is known to ask of the instance is part of Vulkan 1.1
    }
    return usable_names(extensions, count);
}

std::vector<std::string> dlss_device_extensions(VkInstance instance, VkPhysicalDevice device)
{
    VkPhysicalDeviceProperties properties = {};
    vkGetPhysicalDeviceProperties(device, &properties);
    if (properties.vendorID != kNvidia || !library_present()) return {};

    const ValidationOrigin origin("NGX requirements");
    uint32_t count = 0;
    VkExtensionProperties* extensions = nullptr;
    if (NVSDK_NGX_VULKAN_GetFeatureDeviceExtensionRequirements(instance, device, &common().discovery, &count,
                                                               &extensions) == NVSDK_NGX_Result_Success &&
        extensions && count > 0) {
        return usable_names(extensions, count);
    }
    // The names contained in the NGX library 310.9.16, less the one ruled out above.
    return {"VK_NVX_binary_import", "VK_NVX_image_view_handle", "VK_KHR_push_descriptor"};
}

#endif
