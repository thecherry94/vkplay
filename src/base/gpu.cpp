#include "base/gpu.h"

#include "base/dlss.h"
#include "base/dlss_rr.h"
#include "base/log.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <vector>

namespace {

constexpr uint32_t kApiVersion = VK_API_VERSION_1_4;
constexpr const char* kValidationLayer = "VK_LAYER_KHRONOS_validation";

std::atomic<uint32_t> g_validation_errors{0};
thread_local const char* t_origin = nullptr;   // see ValidationOrigin
bool g_validate_shaders = false;               // GpuDesc::validate_shaders

// book-begin: debug-callback
VKAPI_ATTR VkBool32 VKAPI_CALL on_debug_message(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                                VkDebugUtilsMessageTypeFlagsEXT types,
                                                const VkDebugUtilsMessengerCallbackDataEXT* data, void*)
{
    const char* text = data && data->pMessage ? data->pMessage : "(no message)";
    const char* id = data && data->pMessageIdName ? data->pMessageIdName : "";
    const std::string during = t_origin ? std::string(" (during ") + t_origin + ")" : std::string();
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        // Loader chatter about other software's layers is not our bug; only
        // validation-layer errors count against the run.
        if (validation_is_vendors_own(t_origin ? t_origin : "", id, text)) {
            static std::atomic<int> seen = 0;
            const int before = seen++;
            if (before < 3) log_warn("vulkan: not ours, not counted: [{}]{} {}", id, during, text);
            if (before == 3) log_warn("vulkan: more of the same is not shown");
            return VK_FALSE;
        }
        if (g_validate_shaders && validation_is_side_by_side(id, text)) return VK_FALSE;
        if (types & VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT) ++g_validation_errors;
        log_error("vulkan: [{}]{} {}", id, during, text);
    } else {
        log_warn("vulkan: [{}]{} {}", id, during, text);
    }
    return VK_FALSE;
}
// book-end: debug-callback

VkDebugUtilsMessengerCreateInfoEXT messenger_info()
{
    return {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = on_debug_message,
    };
}

bool validation_layer_present()
{
    uint32_t count = 0;
    vkEnumerateInstanceLayerProperties(&count, nullptr);
    std::vector<VkLayerProperties> layers(count);
    vkEnumerateInstanceLayerProperties(&count, layers.data());
    return std::any_of(layers.begin(), layers.end(),
                       [](const VkLayerProperties& l) { return std::strcmp(l.layerName, kValidationLayer) == 0; });
}

// Naming an extension twice is an error.
void add_extension(std::vector<const char*>& extensions, const char* name)
{
    const bool there = std::any_of(extensions.begin(), extensions.end(),
                                   [&](const char* other) { return std::strcmp(other, name) == 0; });
    if (!there) extensions.push_back(name);
}

bool create_instance(const GpuDesc& desc, Gpu& gpu)
{
    if (volkInitialize() != VK_SUCCESS) {
        log_error("Vulkan loader not found (vulkan-1.dll on Windows, libvulkan.so.1 on Linux)");
        return false;
    }
    if (volkGetInstanceVersion() < kApiVersion) {
        log_error("the installed Vulkan loader is older than 1.4");
        return false;
    }

    bool validate = desc.validate;
    if (validate && !validation_layer_present()) {
        if (desc.validate_required) {
            log_error("--validate was given but {} is not installed (install the Vulkan SDK)", kValidationLayer);
            return false;
        }
        log_warn("{} is not installed; running without validation", kValidationLayer);
        validate = false;
    }

    std::vector<const char*> extensions;
    if (desc.present) {
        uint32_t glfw_count = 0;
        const char** glfw_extensions = glfwGetRequiredInstanceExtensions(&glfw_count);
        if (!glfw_extensions) {
            log_error("this system cannot present Vulkan images to a window");
            return false;
        }
        extensions.assign(glfw_extensions, glfw_extensions + glfw_count);
    }
    std::vector<const char*> layers;
    if (validate) {
        add_extension(extensions, VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        add_extension(extensions, VK_EXT_LAYER_SETTINGS_EXTENSION_NAME);
        layers.push_back(kValidationLayer);
    }

    // book-begin: sync-validation
    // Synchronisation validation is off by default in the layer. It is the
    // only thing that notices a barrier with the wrong stage or access mask.
    const VkBool32 enable = VK_TRUE, disable = VK_FALSE, shaders = desc.validate_shaders ? VK_TRUE : VK_FALSE;
    g_validate_shaders = desc.validate_shaders;
    const VkLayerSettingEXT settings[] = {
        {kValidationLayer, "validate_sync", VK_LAYER_SETTING_TYPE_BOOL32_EXT, 1, &enable},
        // Even then it looks at copies, clears and attachments, but not at what
        // a shader does with its images: it would have to guess at which pixels.
        {kValidationLayer, "syncval_shader_accesses_heuristic", VK_LAYER_SETTING_TYPE_BOOL32_EXT, 1, &shaders},
        // Otherwise the layer falls silent after ten messages of a kind. Those
        // that are not ours (validation_is_vendors_own) would use them up.
        {kValidationLayer, "enable_message_limit", VK_LAYER_SETTING_TYPE_BOOL32_EXT, 1, &disable},
    };
    const VkLayerSettingsCreateInfoEXT layer_settings = {
        .sType = VK_STRUCTURE_TYPE_LAYER_SETTINGS_CREATE_INFO_EXT,
        .settingCount = static_cast<uint32_t>(std::size(settings)),
        .pSettings = settings,
    };
    // book-end: sync-validation

    // book-begin: instance
    const VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "vkplay",
        .apiVersion = kApiVersion,
    };
    VkDebugUtilsMessengerCreateInfoEXT debug = messenger_info();
    debug.pNext = &layer_settings;
    const VkInstanceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = validate ? &debug : nullptr,   // messenger for instance creation itself, + layer settings
        .pApplicationInfo = &app,
        .enabledLayerCount = static_cast<uint32_t>(layers.size()),
        .ppEnabledLayerNames = layers.data(),
        .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };
    const VkResult result = vkCreateInstance(&info, nullptr, &gpu.instance);
    if (result != VK_SUCCESS) {
        log_error("vkCreateInstance failed (VkResult {})", static_cast<int>(result));
        return false;
    }
    volkLoadInstance(gpu.instance);
    // book-end: instance

    // book-begin: messenger
    if (validate) {
        // Without the messenger every validation message would be lost and the
        // run would look clean.
        debug.pNext = nullptr;
        const VkResult messenger_result = vkCreateDebugUtilsMessengerEXT(gpu.instance, &debug, nullptr, &gpu.messenger);
        if (messenger_result != VK_SUCCESS) {
            log_error("cannot create the validation message callback (VkResult {})",
                      static_cast<int>(messenger_result));
            return false;
        }
        log_info("validation layers: on (with synchronisation validation)");
    }
    // book-end: messenger
    return true;
}

struct Candidate {
    VkPhysicalDevice device = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties props = {};
    uint32_t queue_family = 0;
    std::string reject;   // empty = usable
};

const char* type_name(VkPhysicalDeviceType type)
{
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return "discrete";
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return "integrated";
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: return "virtual";
    case VK_PHYSICAL_DEVICE_TYPE_CPU: return "cpu";
    default: return "other";
    }
}

// Lower is better.
int type_rank(VkPhysicalDeviceType type)
{
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: return 0;
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 1;
    default: return 2;
    }
}

bool has_extension(VkPhysicalDevice device, const char* name)
{
    uint32_t count = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> extensions(count);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &count, extensions.data());
    return std::any_of(extensions.begin(), extensions.end(), [&](const VkExtensionProperties& e) {
        return std::strcmp(e.extensionName, name) == 0;
    });
}

// book-begin: ray-support
// Rays are traced from ordinary shaders ("ray query"). The third extension
// is not used, but the first one demands it.
constexpr const char* kRayExtensions[] = {
    VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
    VK_KHR_RAY_QUERY_EXTENSION_NAME,
    VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
};

// What the GPU lacks for tracing rays; empty = nothing.
std::string missing_for_rays(VkPhysicalDevice device)
{
    for (const char* name : kRayExtensions) {
        if (!has_extension(device, name)) return std::string("no ray tracing support (") + name + ")";
    }
    VkPhysicalDeviceRayQueryFeaturesKHR ray_query = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
    VkPhysicalDeviceAccelerationStructureFeaturesKHR accel = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,
        .pNext = &ray_query,
    };
    VkPhysicalDeviceFeatures2 features = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &accel};
    vkGetPhysicalDeviceFeatures2(device, &features);
    if (!accel.accelerationStructure) return "ray tracing: acceleration structures are switched off";
    if (!ray_query.rayQuery) return "ray tracing: ray queries are switched off";
    return {};
}
// book-end: ray-support

// book-begin: ray-extras
// Opacity micromaps make tracing faster where the driver offers them. Nothing
// depends on them. Puts them in front of `chain` and returns the new front.
void* add_micromaps(Gpu& gpu, VkPhysicalDeviceOpacityMicromapFeaturesEXT& micromaps, std::vector<const char*>& extensions, void* chain)
{
    micromaps = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_OPACITY_MICROMAP_FEATURES_EXT};
    if (!has_extension(gpu.physical, VK_EXT_OPACITY_MICROMAP_EXTENSION_NAME)) return chain;
    VkPhysicalDeviceFeatures2 offered = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &micromaps};
    vkGetPhysicalDeviceFeatures2(gpu.physical, &offered);
    if (!micromaps.micromap) return chain;
    gpu.micromaps = true;
    extensions.push_back(VK_EXT_OPACITY_MICROMAP_EXTENSION_NAME);
    micromaps = {.sType = micromaps.sType, .pNext = chain, .micromap = VK_TRUE};
    return &micromaps;
}
// book-end: ray-extras

// book-begin: before-ada
// Is this an NVIDIA card whose ray tracing hardware is older than Ada's? No
// property of Vulkan says so directly, but one gives it away: whether threads
// are really sorted if a shader asks for it. Ada was the first that can, and
// the first that decides by itself where a leaf has holes. Older cards offer
// both extensions too, but of the first the driver says that nothing will
// happen. We sort nothing; we only ask.
bool rays_before_ada(VkPhysicalDevice device, uint32_t vendor)
{
    constexpr uint32_t kNvidia = 0x10de;
    if (vendor != kNvidia) return false;
    if (!has_extension(device, VK_NV_RAY_TRACING_INVOCATION_REORDER_EXTENSION_NAME)) return true;
    VkPhysicalDeviceRayTracingInvocationReorderPropertiesNV sorting = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_INVOCATION_REORDER_PROPERTIES_NV};
    VkPhysicalDeviceProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &sorting};
    vkGetPhysicalDeviceProperties2(device, &properties);
    return sorting.rayTracingInvocationReorderReorderingHint == VK_RAY_TRACING_INVOCATION_REORDER_MODE_NONE_NV;
}
// book-end: before-ada

bool quads_share(VkPhysicalDevice device)
{
    VkPhysicalDeviceSubgroupProperties groups = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES};
    VkPhysicalDeviceProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &groups};
    vkGetPhysicalDeviceProperties2(device, &properties);
    return (groups.supportedOperations & VK_SUBGROUP_FEATURE_QUAD_BIT) != 0 && (groups.supportedStages & VK_SHADER_STAGE_FRAGMENT_BIT) != 0;
}

// For --shader-stats. In front of `chain`, as above.
void* add_shader_stats(Gpu& gpu, VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR& stats, std::vector<const char*>& extensions, void* chain)
{
    if (!has_extension(gpu.physical, VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME)) {
        log_warn("--shader-stats: this driver tells nothing about shaders");
        return chain;
    }
    gpu.shader_stats = true;
    extensions.push_back(VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME);
    stats = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR, .pNext = chain, .pipelineExecutableInfo = VK_TRUE};
    return &stats;
}

// Finds a queue family that can draw and, if asked for, present to a window.
bool find_queue_family(VkInstance instance, VkPhysicalDevice device, bool present, uint32_t& family)
{
    uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, families.data());
    for (uint32_t i = 0; i < count; ++i) {
        if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
            (!present || glfwGetPhysicalDevicePresentationSupport(instance, device, i))) {
            family = i;
            return true;
        }
    }
    return false;
}

// A queue family that computes but cannot draw. UINT32_MAX: there is none.
uint32_t compute_family(VkPhysicalDevice device)
{
    uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, families.data());
    for (uint32_t i = 0; i < count; ++i) {
        if ((families[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) == VK_QUEUE_COMPUTE_BIT) return i;
    }
    return UINT32_MAX;
}

std::vector<Candidate> list_devices(VkInstance instance, bool present)
{
    uint32_t count = 0;
    vkEnumeratePhysicalDevices(instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    vkEnumeratePhysicalDevices(instance, &count, devices.data());

    std::vector<Candidate> candidates;
    for (VkPhysicalDevice device : devices) {
        Candidate c;
        c.device = device;
        vkGetPhysicalDeviceProperties(device, &c.props);
        if (c.props.apiVersion < kApiVersion) {
            c.reject = "driver does not support Vulkan 1.4";
        } else if (present && !has_extension(device, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
            c.reject = "no swapchain support";
        } else if (!find_queue_family(instance, device, present, c.queue_family)) {
            c.reject = present ? "no queue that can draw and present" : "no queue that can draw";
        } else {
            c.reject = missing_for_rays(device);
        }
        candidates.push_back(c);
    }
    return candidates;
}

std::string lower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

// book-begin: select-device
// Returns the index into candidates, or -1.
int select_device(const std::vector<Candidate>& candidates, const std::string& selector)
{
    const bool is_index = !selector.empty() && std::all_of(selector.begin(), selector.end(), [](unsigned char c) {
        return std::isdigit(c) != 0;
    });

    int best = -1;
    for (int i = 0; i < static_cast<int>(candidates.size()); ++i) {
        const Candidate& c = candidates[i];
        if (!c.reject.empty()) continue;
        if (is_index) {
            if (selector == std::to_string(i)) return i;
        } else if (!selector.empty()) {
            if (lower(c.props.deviceName).find(lower(selector)) != std::string::npos) return i;
        } else if (best < 0 || type_rank(c.props.deviceType) < type_rank(candidates[best].props.deviceType)) {
            best = i;
        }
    }
    return best;
}
// book-end: select-device

bool pick_device(const GpuDesc& desc, Gpu& gpu)
{
    const std::vector<Candidate> candidates = list_devices(gpu.instance, desc.present);
    for (size_t i = 0; i < candidates.size(); ++i) {
        const Candidate& c = candidates[i];
        log_info("GPU {}: {} ({}, Vulkan {}.{}.{}){}{}", i, c.props.deviceName, type_name(c.props.deviceType),
                 VK_API_VERSION_MAJOR(c.props.apiVersion), VK_API_VERSION_MINOR(c.props.apiVersion),
                 VK_API_VERSION_PATCH(c.props.apiVersion), c.reject.empty() ? "" : " - not usable: ", c.reject);
    }

    const int chosen = select_device(candidates, desc.selector);
    if (chosen < 0) {
        if (desc.selector.empty()) {
            log_error("no usable GPU found (need Vulkan 1.4, ray queries and a queue that can draw and present)");
        } else {
            log_error("no usable GPU matches --gpu '{}' (see the list above)", desc.selector);
        }
        return false;
    }
    gpu.physical = candidates[chosen].device;
    gpu.queue_family = candidates[chosen].queue_family;
    gpu.name = candidates[chosen].props.deviceName;
    gpu.rays_before_ada = rays_before_ada(gpu.physical, candidates[chosen].props.vendorID);
    gpu.quads_share = quads_share(gpu.physical);
    log_info("selected: {}", gpu.name);
    return true;
}

bool create_device(const GpuDesc& desc, Gpu& gpu)
{
    const float priority = 1.0f;
    const VkDeviceQueueCreateInfo queue = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = gpu.queue_family,
        .queueCount = 1,
        .pQueuePriorities = &priority,
    };
    // One that cannot draw is one that works while another draws.
    const float patience = 0.0f;
    gpu.beside_family = compute_family(gpu.physical);
    gpu.families[0] = gpu.queue_family, gpu.families[1] = gpu.beside_family;
    VkDeviceQueueCreateInfo queues[2] = {queue, queue};
    queues[1].queueFamilyIndex = gpu.beside_family, queues[1].pQueuePriorities = &patience;
    // book-begin: device-features
    // The modern baseline: no render passes, no legacy synchronisation.
    // Slang implements SV_VertexID as gl_VertexIndex - gl_BaseVertex, which
    // needs the draw-parameters feature.
    VkPhysicalDeviceVulkan11Features features11 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
        .shaderDrawParameters = VK_TRUE,
    };
    // Shaders read buffers through their address and pick textures from one
    // large table that is filled while in use and may have gaps.
    VkPhysicalDeviceVulkan12Features features12 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .pNext = &features11,
        .shaderSampledImageArrayNonUniformIndexing = VK_TRUE,
        .descriptorBindingSampledImageUpdateAfterBind = VK_TRUE,
        .descriptorBindingPartiallyBound = VK_TRUE,
        .runtimeDescriptorArray = VK_TRUE,
        .scalarBlockLayout = VK_TRUE,   // structs read through an address are packed as Slang does it
        .bufferDeviceAddress = VK_TRUE,
    };
    VkPhysicalDeviceVulkan13Features features13 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pNext = &features12,
        .shaderDemoteToHelperInvocation = VK_TRUE,   // what Slang compiles `discard` to
        .synchronization2 = VK_TRUE,
        .dynamicRendering = VK_TRUE,
    };
    // Push descriptors: every Vulkan 1.4 device has them.
    VkPhysicalDeviceVulkan14Features features14 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES,
        .pNext = &features13,
        .pushDescriptor = VK_TRUE,
    };
    VkPhysicalDeviceRayQueryFeaturesKHR ray_query = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR,
        .pNext = &features14,
        .rayQuery = VK_TRUE,
    };
    VkPhysicalDeviceAccelerationStructureFeaturesKHR accel = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,
        .pNext = &ray_query,
        .accelerationStructure = VK_TRUE,
    };
    // Optional: being told when a presented picture is really on the screen.
    VkPhysicalDevicePresentWaitFeaturesKHR present_wait = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR};
    VkPhysicalDevicePresentIdFeaturesKHR present_id = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR, .pNext = &present_wait};
    if (desc.present && has_extension(gpu.physical, VK_KHR_PRESENT_WAIT_EXTENSION_NAME) &&
        has_extension(gpu.physical, VK_KHR_PRESENT_ID_EXTENSION_NAME)) {
        VkPhysicalDeviceFeatures2 offered = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &present_id};
        vkGetPhysicalDeviceFeatures2(gpu.physical, &offered);
        gpu.present_wait = present_id.presentId && present_wait.presentWait;
    }
    VkPhysicalDeviceFeatures offered_features = {};
    vkGetPhysicalDeviceFeatures(gpu.physical, &offered_features);
    gpu.bc_textures = offered_features.textureCompressionBC == VK_TRUE;
    VkPhysicalDeviceFeatures2 features = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext = &accel,
        // samplerAnisotropy: optional in Vulkan 1.0, required (with at least 16x) of every Vulkan 1.4 device.
        // The extended formats: every Vulkan 1.4 device has them (B10G11R11 in bloom.slang).
        // independentBlend: a pipeline may write some images and leave others
        // alone; every GPU that traces rays can do it.
        .features = {.independentBlend = VK_TRUE, .samplerAnisotropy = VK_TRUE, .textureCompressionBC = offered_features.textureCompressionBC,
                     .shaderStorageImageExtendedFormats = VK_TRUE},
    };
    // book-end: device-features
    std::vector<const char*> extensions(std::begin(kRayExtensions), std::end(kRayExtensions));
    VkPhysicalDeviceOpacityMicromapFeaturesEXT micromaps;
    features.pNext = add_micromaps(gpu, micromaps, extensions, &accel);
    VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR stats;
    if (desc.shader_stats) features.pNext = add_shader_stats(gpu, stats, extensions, features.pNext);
    log_info("opacity micromaps: {}", gpu.micromaps ? "available" : "not available");
    gpu.memory_budget = has_extension(gpu.physical, VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    if (gpu.memory_budget) extensions.push_back(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    if (desc.present) extensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    if (gpu.present_wait) {
        extensions.push_back(VK_KHR_PRESENT_ID_EXTENSION_NAME);
        extensions.push_back(VK_KHR_PRESENT_WAIT_EXTENSION_NAME);
    }
    if (gpu.present_wait) features11.pNext = &present_id;   // the end of the chain
    // book-begin: dlss-extensions
    // DLSS brings its own list, and so does its Ray Reconstruction. Each gets
    // all of its list or nothing: with a part missing it could not start, and
    // dlss_create and dlss_rr_create say so.
    const auto enable_all = [&](const char* who, const std::vector<std::string>& names) {
        for (const std::string& name : names) {
            if (has_extension(gpu.physical, name.c_str())) continue;
            log_warn("{} will not be available: the driver does not offer {}", who, name);
            return false;
        }
        for (const std::string& name : names) add_extension(extensions, name.c_str());
        return !names.empty();
    };
    std::vector<std::string> dlss_names, dlss_rr_names;   // own the names in `extensions`
    if (desc.dlss) {
        dlss_names = dlss_device_extensions(gpu.physical);
        dlss_rr_names = dlss_rr_device_extensions(gpu.physical);
    }
    gpu.dlss_extensions = enable_all("DLSS", dlss_names);
    gpu.dlss_rr_extensions = enable_all("DLSS Ray Reconstruction", dlss_rr_names);
    // book-end: dlss-extensions
    const VkDeviceCreateInfo info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &features,
        .queueCreateInfoCount = gpu.beside_family != UINT32_MAX ? 2u : 1u,
        .pQueueCreateInfos = queues,
        .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };
    const VkResult result = vkCreateDevice(gpu.physical, &info, nullptr, &gpu.device);
    if (result != VK_SUCCESS) {
        log_error("vkCreateDevice failed (VkResult {})", static_cast<int>(result));
        return false;
    }
    volkLoadDevice(gpu.device);
    vkGetDeviceQueue(gpu.device, gpu.queue_family, 0, &gpu.queue);
    if (gpu.beside_family != UINT32_MAX) vkGetDeviceQueue(gpu.device, gpu.beside_family, 0, &gpu.beside);
    return true;
}

bool create_allocator(Gpu& gpu)
{
    // book-begin: allocator
    VmaAllocatorCreateInfo info = {
        .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT | (gpu.memory_budget ? VmaAllocatorCreateFlags(VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT) : 0u),
        .physicalDevice = gpu.physical,
        .device = gpu.device,
        .instance = gpu.instance,
        .vulkanApiVersion = kApiVersion,
    };
    VmaVulkanFunctions functions = {};
    if (vmaImportVulkanFunctionsFromVolk(&info, &functions) != VK_SUCCESS) {
        log_error("could not hand the Vulkan functions to the memory allocator");
        return false;
    }
    info.pVulkanFunctions = &functions;
    // book-end: allocator
    const VkResult result = vmaCreateAllocator(&info, &gpu.allocator);
    if (result != VK_SUCCESS) {
        log_error("vmaCreateAllocator failed (VkResult {})", static_cast<int>(result));
        return false;
    }
    return true;
}

}   // namespace

bool gpu_create(const GpuDesc& desc, Gpu& out)
{
    if (create_instance(desc, out) && pick_device(desc, out) && create_device(desc, out) && create_allocator(out)) {
        return true;
    }
    gpu_destroy(out);
    return false;
}

GpuMemory gpu_memory(const Gpu& gpu)
{
    const VkPhysicalDeviceMemoryProperties* memory = nullptr;
    vmaGetMemoryProperties(gpu.allocator, &memory);
    VmaBudget budgets[VK_MAX_MEMORY_HEAPS] = {};
    vmaGetHeapBudgets(gpu.allocator, budgets);
    GpuMemory all;
    for (uint32_t i = 0; i < memory->memoryHeapCount; ++i) {
        if (!(memory->memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)) continue;
        all.taken += budgets[i].usage;
        all.allowed += budgets[i].budget;
        all.size += memory->memoryHeaps[i].size;
        all.blocks += budgets[i].statistics.blockBytes;
        all.used += budgets[i].statistics.allocationBytes;
    }
    return all;
}

void gpu_destroy(Gpu& gpu)
{
    if (gpu.allocator) vmaDestroyAllocator(gpu.allocator);
    if (gpu.device) vkDestroyDevice(gpu.device, nullptr);
    if (gpu.messenger) vkDestroyDebugUtilsMessengerEXT(gpu.instance, gpu.messenger, nullptr);
    if (gpu.instance) vkDestroyInstance(gpu.instance, nullptr);
    gpu = {};
}

bool gpu_run_commands(Gpu& gpu, const std::function<void(VkCommandBuffer)>& record)
{
    const VkCommandPoolCreateInfo pool_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
        .queueFamilyIndex = gpu.queue_family,
    };
    VkCommandPool pool = VK_NULL_HANDLE;
    if (vkCreateCommandPool(gpu.device, &pool_info, nullptr, &pool) != VK_SUCCESS) {
        log_error("cannot create a command pool");
        return false;
    }
    const VkCommandBufferAllocateInfo alloc_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    const VkFenceCreateInfo fence_info = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence = VK_NULL_HANDLE;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    const VkCommandBufferBeginInfo begin = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    VkResult result = vkCreateFence(gpu.device, &fence_info, nullptr, &fence);
    if (result == VK_SUCCESS) result = vkAllocateCommandBuffers(gpu.device, &alloc_info, &cmd);
    if (result == VK_SUCCESS) result = vkBeginCommandBuffer(cmd, &begin);
    bool refused = false;
    // book-begin: refuse-to-submit
    if (result == VK_SUCCESS) {
        const uint32_t errors = validation_error_count();
        record(cmd);
        result = vkEndCommandBuffer(cmd);
        // Commands known to be wrong can hang the GPU, and then the system
        // resets the driver under every other program.
        refused = validation_error_count() != errors;
    }
    // book-end: refuse-to-submit
    if (result == VK_SUCCESS && !refused) {
        const VkCommandBufferSubmitInfo cmd_info = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .commandBuffer = cmd,
        };
        const VkSubmitInfo2 submit = {
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
            .commandBufferInfoCount = 1,
            .pCommandBufferInfos = &cmd_info,
        };
        result = vkQueueSubmit2(gpu.queue, 1, &submit, fence);
        if (result == VK_SUCCESS) {
            const uint64_t limit = gpu.wait_limit_seconds ? gpu.wait_limit_seconds * 1'000'000'000ull : UINT64_MAX;
            result = vkWaitForFences(gpu.device, 1, &fence, VK_TRUE, limit);
            if (result == VK_TIMEOUT) {
                // Nothing the GPU may still be using can be released, so
                // there is no orderly way on from here.
                log_error("the GPU has not finished after {} seconds; giving up", gpu.wait_limit_seconds);
                std::_Exit(1);
            }
        }
    }
    vkDestroyFence(gpu.device, fence, nullptr);
    vkDestroyCommandPool(gpu.device, pool, nullptr);
    if (refused) log_error("commands not submitted: validation found errors in them");
    if (result != VK_SUCCESS) log_error("submitting commands failed (VkResult {})", static_cast<int>(result));
    return result == VK_SUCCESS && !refused;
}

// book-begin: inject-error
void gpu_inject_error(Gpu& gpu, std::string_view kind)
{
    if (kind == "validation") {
        const VkDebugUtilsMessengerCallbackDataEXT data = {
            .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CALLBACK_DATA_EXT,
            .pMessageIdName = "vkplay-injected-error",
            .pMessage = "injected validation error (--inject-error validation)",
        };
        if (gpu.messenger) {
            vkSubmitDebugUtilsMessageEXT(gpu.instance, VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
                                         VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT, &data);
        }
    } else if (kind == "many") {
        for (int i = 0; i < 20; ++i) gpu_inject_error(gpu, "sync");
    } else if (kind == "sync") {
        // Two copies into the same bytes with no barrier between them: legal
        // API usage call by call, but a write-after-write hazard.
        const VkBufferCreateInfo buffer_info = {
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = 64,
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        };
        const VmaAllocationCreateInfo alloc_info = {.usage = VMA_MEMORY_USAGE_AUTO};
        VkBuffer source = VK_NULL_HANDLE, target = VK_NULL_HANDLE;
        VmaAllocation source_memory = VK_NULL_HANDLE, target_memory = VK_NULL_HANDLE;
        vmaCreateBuffer(gpu.allocator, &buffer_info, &alloc_info, &source, &source_memory, nullptr);
        vmaCreateBuffer(gpu.allocator, &buffer_info, &alloc_info, &target, &target_memory, nullptr);
        if (source && target) {
            gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
                const VkBufferCopy region = {.size = 64};
                vkCmdCopyBuffer(cmd, source, target, 1, &region);
                vkCmdCopyBuffer(cmd, source, target, 1, &region);
            });
        }
        if (source) vmaDestroyBuffer(gpu.allocator, source, source_memory);
        if (target) vmaDestroyBuffer(gpu.allocator, target, target_memory);
    }
}
// book-end: inject-error

uint32_t validation_error_count()
{
    return g_validation_errors.load();
}

bool validation_is_vendors_own(std::string_view origin, std::string_view id, std::string_view text)
{
    if (origin != "NGX evaluate" || !id.starts_with("SYNC-HAZARD-")) return false;
    // Objects are written as "VkImage 0x1150000000115[name]".
    size_t objects = 0;
    for (size_t at = text.find(" 0x"); at != text.npos; at = text.find(" 0x", at + 1), ++objects) {
        const size_t end = text.find_first_not_of("0123456789abcdef", at + 3);
        if (end == text.npos || !text.substr(end).starts_with("[nv.ngx.")) return false;
    }
    return objects > 0;
}

// book-begin: side-by-side-writes
bool validation_is_side_by_side(std::string_view id, std::string_view text)
{
    return id == "SYNC-HAZARD-WRITE-AFTER-WRITE" && text.starts_with("vkCmdDispatch") && text.find("previously written by another vkCmdDispatch") != text.npos;
}
// book-end: side-by-side-writes

ValidationOrigin::ValidationOrigin(const char* what) : before_(t_origin)
{
    t_origin = what;
}

ValidationOrigin::~ValidationOrigin()
{
    t_origin = before_;
}
