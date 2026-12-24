#include "base/ngx.h"

#if VKPLAY_HAS_DLSS

#include "base/log.h"
#include "base/platform.h"

#include <algorithm>
#include <filesystem>
#include <format>
#include <string_view>

namespace {

constexpr uint32_t kNvidia = 0x10DE;

// NGX wants to know who is asking. NVIDIA hands out application numbers for
// released games; everyone else names a "project" by a GUID of their own
// (guide 5.2.1). This one was made up for vkplay.
constexpr const char* kProjectId = "6d1f7c52-3b0e-4c8a-9e47-5a2b8c90d3f1";
constexpr const char* kEngineVersion = "1.0";

// How many sessions there are, and on which device.
int g_users = 0;
VkDevice g_device = VK_NULL_HANDLE;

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
    NVSDK_NGX_FeatureDiscoveryInfo discovery = {};   // all but the feature it is about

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

NVSDK_NGX_FeatureDiscoveryInfo discovery(const NgxFeature& feature)
{
    NVSDK_NGX_FeatureDiscoveryInfo about = common().discovery;
    about.FeatureID = feature.id;
    return about;
}

bool library_present(const NgxFeature& feature)
{
    std::error_code ec;
    return std::filesystem::is_regular_file(executable_dir() / feature.library, ec);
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

}   // namespace

std::string ngx_result_text(NVSDK_NGX_Result result)
{
    std::string text;
    if (const wchar_t* wide = GetNGXResultAsString(result)) {
        for (; *wide; ++wide) text += *wide < 128 ? static_cast<char>(*wide) : '?';
    }
    return std::format("{} (0x{:08x})", text, static_cast<uint32_t>(result));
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

NVSDK_NGX_Resource_VK ngx_resource(const GpuImage& image, VkImageAspectFlags aspect, bool writable)
{
    return NVSDK_NGX_Create_ImageView_Resource_VK(image.view, image.image, {aspect, 0, 1, 0, 1}, image.format,
                                                  image.extent.width, image.extent.height, writable);
}

void ngx_wait_for_everything(VkCommandBuffer cmd)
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

// Why this computer cannot have it, in words, or `otherwise`. Asked only once it is known that it cannot:
// the answer takes a third of a second, as long as starting.
std::string NgxSession::unsupported(const std::string& otherwise) const
{
    const NVSDK_NGX_FeatureDiscoveryInfo about = discovery(feature_);
    NVSDK_NGX_FeatureRequirement requirement = {};
    if (NVSDK_NGX_VULKAN_GetFeatureRequirements(gpu_.instance, gpu_.physical, &about, &requirement) != NVSDK_NGX_Result_Success) return otherwise;
    const uint32_t lacking = static_cast<uint32_t>(requirement.FeatureSupported);
    if (lacking & NVSDK_NGX_FeatureSupportResult_AdapterUnsupported) return std::format("{} has no {} (an RTX GPU is needed)", gpu_.name, feature_.name);
    if (lacking & NVSDK_NGX_FeatureSupportResult_DriverVersionUnsupported) return "the NVIDIA driver is too old";
    if (lacking & NVSDK_NGX_FeatureSupportResult_OSVersionBelowMinimumSupported) {
        requirement.MinOSVersion[sizeof(requirement.MinOSVersion) - 1] = '\0';
        return std::format("the operating system is too old (at least {})", requirement.MinOSVersion);
    }
    return otherwise;
}

// Whether ngx_device_extensions still lists all that the library wants.
bool NgxSession::extensions_known(std::string& why_not) const
{
    const NVSDK_NGX_FeatureDiscoveryInfo about = discovery(feature_);
    uint32_t count = 0;
    VkExtensionProperties* asked = nullptr;
    if (NVSDK_NGX_VULKAN_GetFeatureDeviceExtensionRequirements(gpu_.instance, gpu_.physical, &about, &count, &asked) != NVSDK_NGX_Result_Success || !asked) return true;
    const std::vector<std::string> enabled = ngx_device_extensions(feature_, gpu_.physical);
    for (const std::string& name : usable_names(asked, count)) {
        if (std::ranges::find(enabled, name) != enabled.end()) continue;
        why_not = std::format("this version of {} needs {}, which is missing in ngx_device_extensions", feature_.library, name);
        return false;
    }
    return true;
}

// book-begin: availability
bool NgxSession::start(std::string& why_not, bool verbose)
{
    VkPhysicalDeviceProperties properties = {};
    vkGetPhysicalDeviceProperties(gpu_.physical, &properties);
    if (properties.vendorID != kNvidia) {
        why_not = std::format("needs an NVIDIA RTX GPU, this is {}", properties.deviceName);
        return false;
    }
    if (!library_present(feature_)) {
        why_not = std::format("{} is missing next to the program", feature_.library);
        return false;
    }
    if (!(gpu_.*feature_.extensions)) {
        why_not = std::format("the device was created without the extensions {} needs (GpuDesc::dlss, or an old driver)",
                              feature_.name);
        return false;
    }

    const ValidationOrigin origin("NGX start");
    // The pinned library asks for no more than we know of. That takes 10 ms, so it is only looked after where errors are looked for.
    if (gpu_.messenger && !extensions_known(why_not)) return false;
    Common& shared = common();
    shared.info.LoggingInfo.MinimumLoggingLevel = verbose ? NVSDK_NGX_LOGGING_LEVEL_ON : NVSDK_NGX_LOGGING_LEVEL_OFF;

    if (g_users > 0 && g_device != gpu_.device) {
        why_not = "NGX is already in use on another device";
        return false;
    }
    NVSDK_NGX_Result result = NVSDK_NGX_Result_Success;
    if (g_users == 0) {
        result = NVSDK_NGX_VULKAN_Init_with_ProjectID(
            kProjectId, NVSDK_NGX_ENGINE_TYPE_CUSTOM, kEngineVersion, shared.data_folder.c_str(), gpu_.instance,
            gpu_.physical, gpu_.device, vkGetInstanceProcAddr, vkGetDeviceProcAddr, &shared.info,
            NVSDK_NGX_Version_API);
        if (result != NVSDK_NGX_Result_Success) {
            why_not = unsupported(std::format("NGX does not start: {}", ngx_result_text(result)));
            return false;
        }
    }
    g_device = gpu_.device;
    ++g_users;
    started_ = true;

    result = NVSDK_NGX_VULKAN_GetCapabilityParameters(&capabilities);
    if (result == NVSDK_NGX_Result_Success) result = NVSDK_NGX_VULKAN_AllocateParameters(&parameters);
    if (result != NVSDK_NGX_Result_Success) {
        why_not = std::format("NGX gives no parameters: {}", ngx_result_text(result));
        return false;
    }

    int needs_driver = 0, available = 0;
    unsigned int major = 0, minor = 0;
    capabilities->Get(feature_.needs_driver, &needs_driver);
    if (needs_driver) {
        capabilities->Get(feature_.driver_major, &major);
        capabilities->Get(feature_.driver_minor, &minor);
        why_not = std::format("the NVIDIA driver is too old, {} needs {}.{} or newer", feature_.name, major, minor);
        return false;
    }
    result = capabilities->Get(feature_.available, &available);
    if (result != NVSDK_NGX_Result_Success || !available) {
        int reason = static_cast<int>(NVSDK_NGX_Result_Fail);
        capabilities->Get(feature_.init_result, &reason);
        why_not = unsupported(std::format("NGX refuses it on this system: {}", ngx_result_text(static_cast<NVSDK_NGX_Result>(reason))));
        return false;
    }
    return true;
}
// book-end: availability

// book-begin: shutdown
// In this order: nothing may still be running on the GPU, then the feature,
// the parameter lists, NGX itself with its last user; and all of it before the Vulkan device.
NgxSession::~NgxSession()
{
    const ValidationOrigin origin("NGX shutdown");
    release();
    if (parameters) NVSDK_NGX_VULKAN_DestroyParameters(parameters);
    if (capabilities) NVSDK_NGX_VULKAN_DestroyParameters(capabilities);
    if (started_ && --g_users == 0) NVSDK_NGX_VULKAN_Shutdown1(gpu_.device);
}

void NgxSession::release()
{
    if (!handle) return;
    vkDeviceWaitIdle(gpu_.device);
    NVSDK_NGX_VULKAN_ReleaseFeature(handle);
    handle = nullptr;
}
// book-end: shutdown

VkExtent2D NgxSession::render_size(VkExtent2D output, UpscalerQuality quality)
{
    // The query is a function pointer in the parameter list. (The SDK's
    // wrapper for it is in a header that needs Direct3D's as well.)
    void* pointer = nullptr;
    capabilities->Get(feature_.optimal_size, &pointer);
    if (!pointer) return {};
    capabilities->Set(NVSDK_NGX_Parameter_Width, output.width);
    capabilities->Set(NVSDK_NGX_Parameter_Height, output.height);
    capabilities->Set(NVSDK_NGX_Parameter_PerfQualityValue, static_cast<int>(ngx_quality(quality)));
    capabilities->Set(NVSDK_NGX_Parameter_RTXValue, 0);
    const auto query = reinterpret_cast<PFN_NVSDK_NGX_DLSS_GetOptimalSettingsCallback>(pointer);
    unsigned int width = 0, height = 0;
    if (query(capabilities) != NVSDK_NGX_Result_Success ||
        capabilities->Get(NVSDK_NGX_Parameter_OutWidth, &width) != NVSDK_NGX_Result_Success ||
        capabilities->Get(NVSDK_NGX_Parameter_OutHeight, &height) != NVSDK_NGX_Result_Success) {
        return {};
    }
    // Zero: this mode is not offered.
    if (width == 0 || height == 0 || width > output.width || height > output.height) return {};
    return {width, height};
}

// book-begin: ngx-extensions
// What the pinned library needs of the device; of the instance it needs
// nothing beyond Vulkan 1.1. NGX could be asked, but whoever asks wakes
// NVIDIA's updater: five programs for each feature, at every start, whether
// DLSS is wanted or not. They may outlive ours, and once 5000 of them ate all
// memory during a night of tests. NgxSession::start, which wakes it anyway,
// asks whether this list is still right, if validation is on.
std::vector<std::string> ngx_device_extensions(const NgxFeature& feature, VkPhysicalDevice device)
{
    VkPhysicalDeviceProperties properties = {};
    vkGetPhysicalDeviceProperties(device, &properties);
    if (properties.vendorID != kNvidia || !library_present(feature)) return {};
    return {"VK_NVX_binary_import", "VK_NVX_image_view_handle", "VK_KHR_push_descriptor", "VK_KHR_buffer_device_address"};
}
// book-end: ngx-extensions

#endif
