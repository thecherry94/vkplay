#include "base/dlss_rr.h"

#include "base/dlss.h"
#include "base/log.h"
#include "base/ngx.h"

#include <cstring>

// "Guide" is the DLSS-RR Integration Guide of SDK 310.9.16; "DLSS guide" the
// Programming Guide it builds upon.

// book-begin: signs
// What Ray Reconstruction wants, and what we have.
//
// Motion and jitter. Guide 3.4.6 and 3.6 refer to the DLSS guide, so both are
// as derived in dlss.cpp: motion = previous - current, jitter = how far the
// picture moves; render pixels, x right, y down; scale +1. NVIDIA's Vulkan
// sample (vk_denoise_dlssrr) agrees: it shifts the *sampling point* by j,
//     pixelCenter += jitter
// which moves the picture by -j, and hands over -j.
//
// Matrices. Guide 3.4.9: "Row Major Order and use left multiplication", that
// is, a point is a row and stands on the left:
//     p' = p * M,       numbers stored row after row.
// We write p' = N * p with p a column, and GLM stores column after column.
// The same mapping needs M = transpose(N), and the rows of M are the columns
// of N: the numbers lie in memory in the same order. Nothing to do. (The
// sample comes to the same conclusion.)
//
// The y axis of clip space points up, as in Direct3D, so Vulkan's flip has to
// come out of our projection. The guide does not say so and the sample leaves
// the flip in; test_dlss_rr settled it. With y down, the distance of what a
// moving mirror shows is of no use at all (error 0.222, without the distance
// 0.221); with y up the error is 0.108.
//
// Depth: near / distance, straight from the depth buffer: InUseHWDepth with
// DepthInverted. How it becomes a distance is in the projection matrix,
// which can be inverted although it has no far plane.
std::array<float, 16> dlss_rr_matrix(const glm::mat4& m)
{
    std::array<float, 16> numbers;
    static_assert(sizeof(numbers) == sizeof(m));
    std::memcpy(numbers.data(), &m, sizeof(m));
    return numbers;
}

std::array<float, 16> dlss_rr_projection(glm::mat4 proj)
{
    for (int column = 0; column < 4; ++column) proj[column][1] = -proj[column][1];
    return dlss_rr_matrix(proj);
}
// book-end: signs

#if !VKPLAY_HAS_DLSS_RR

std::unique_ptr<RayReconstruction> dlss_rr_create(Gpu&, std::string& why_not, bool)
{
    why_not = "not in this build (VKPLAY_DLSS or VKPLAY_DLSS_RR is off, or the SDK could not be downloaded)";
    return nullptr;
}

std::vector<std::string> dlss_rr_device_extensions(VkPhysicalDevice)
{
    return {};
}

#else

#include <nvsdk_ngx_helpers_dlssd_vk.h>

namespace {

constexpr NgxFeature kRayReconstruction = {
    .name = "DLSS Ray Reconstruction",
    .id = NVSDK_NGX_Feature_RayReconstruction,
    .library = VKPLAY_DLSS_RR_FILE,
    .extensions = &Gpu::dlss_rr_extensions,
    .available = NVSDK_NGX_Parameter_SuperSamplingDenoising_Available,
    .init_result = NVSDK_NGX_Parameter_SuperSamplingDenoising_FeatureInitResult,
    .needs_driver = NVSDK_NGX_Parameter_SuperSamplingDenoising_NeedsUpdatedDriver,
    .driver_major = NVSDK_NGX_Parameter_SuperSamplingDenoising_MinDriverVersionMajor,
    .driver_minor = NVSDK_NGX_Parameter_SuperSamplingDenoising_MinDriverVersionMinor,
    .optimal_size = NVSDK_NGX_Parameter_DLSSDOptimalSettingsCallback,
};

class DlssRr final : public RayReconstruction {
public:
    explicit DlssRr(Gpu& gpu) : gpu_(gpu), ngx_(gpu, kRayReconstruction) {}
    bool start(std::string& why_not, bool verbose) { return ngx_.start(why_not, verbose); }

    VkExtent2D render_size(VkExtent2D output, UpscalerQuality quality) override { return ngx_.render_size(output, quality); }
    bool resize(VkExtent2D render, VkExtent2D output, UpscalerQuality quality) override;
    bool evaluate(const RayReconstructionInputs& in) override;
    uint64_t memory() override;

private:
    bool fits(const RayReconstructionInputs& in) const;

    Gpu& gpu_;
    NgxSession ngx_;
    VkExtent2D render_ = {}, output_ = {};
    UpscalerQuality quality_ = UpscalerQuality::Quality;
    bool fresh_ = true;           // no frame seen since the feature was created
    bool failure_logged_ = false;
};

// book-begin: create-feature
bool DlssRr::resize(VkExtent2D render, VkExtent2D output, UpscalerQuality quality)
{
    if (ngx_.handle && same_size(render, render_) && same_size(output, output_) && quality == quality_) return true;
    const ValidationOrigin origin("NGX create");
    ngx_.release();
    fresh_ = true;
    failure_logged_ = false;
    if (output.width < 64 || output.height < 32) {   // DLSS guide 5.3
        log_error("DLSS Ray Reconstruction: {}x{} is too small", output.width, output.height);
        return false;
    }

    // The flags mean what they mean in dlss.cpp. AutoExposure is not among
    // them: not supported here (guide 3.7). The preset stays the default,
    // which the guide recommends (3.13).
    NVSDK_NGX_DLSSD_Create_Params info = {
        .InDenoiseMode = NVSDK_NGX_DLSS_Denoise_Mode_DLUnified,
        .InRoughnessMode = NVSDK_NGX_DLSS_Roughness_Mode_Packed,   // in the normals' fourth channel
        .InUseHWDepth = NVSDK_NGX_DLSS_Depth_Type_HW,
        .InWidth = render.width,
        .InHeight = render.height,
        .InTargetWidth = output.width,
        .InTargetHeight = output.height,
        .InPerfQualityValue = ngx_quality(quality),
        .InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_IsHDR | NVSDK_NGX_DLSS_Feature_Flags_MVLowRes |
                                NVSDK_NGX_DLSS_Feature_Flags_DepthInverted,
        .InEnableOutputSubrects = false,
    };
    for (const char* name : {NVSDK_NGX_Parameter_RayReconstruction_Hint_Render_Preset_DLAA, NVSDK_NGX_Parameter_RayReconstruction_Hint_Render_Preset_Quality,
                             NVSDK_NGX_Parameter_RayReconstruction_Hint_Render_Preset_Balanced, NVSDK_NGX_Parameter_RayReconstruction_Hint_Render_Preset_Performance,
                             NVSDK_NGX_Parameter_RayReconstruction_Hint_Render_Preset_UltraPerformance}) {
        NVSDK_NGX_Parameter_SetUI(ngx_.parameters, name, preset);
    }
    NVSDK_NGX_Result result = NVSDK_NGX_Result_Fail;
    const bool submitted = gpu_run_commands(gpu_, [&](VkCommandBuffer cmd) {
        result = NGX_VULKAN_CREATE_DLSSD_EXT1(gpu_.device, cmd, 1, 1, &ngx_.handle, ngx_.parameters, &info);
    });
    if (result != NVSDK_NGX_Result_Success || !submitted) {
        log_error("DLSS Ray Reconstruction: cannot be set up for {}x{} to {}x{}: {}", render.width, render.height,
                  output.width, output.height, submitted ? ngx_result_text(result) : "the commands were not submitted");
        if (result == NVSDK_NGX_Result_Success) ngx_.release();
        ngx_.handle = nullptr;
        return false;
    }
    render_ = render;
    output_ = output;
    quality_ = quality;
    log_info("DLSS Ray Reconstruction: {}, {}x{} to {}x{}", upscaler_quality_name(quality), render.width, render.height,
             output.width, output.height);
    return true;
}
// book-end: create-feature

bool DlssRr::fits(const RayReconstructionInputs& in) const
{
    for (const GpuImage* image : {in.frame.color, in.frame.depth, in.frame.motion, in.diffuse_albedo, in.specular_albedo,
                                  in.normal_roughness}) {
        if (!image || !same_size(image->extent, render_)) return false;
    }
    for (const GpuImage* image : {in.specular_distance, in.specular_motion}) {
        if (image && !same_size(image->extent, render_)) return false;
    }
    return ngx_.handle && in.frame.output && same_size(in.frame.output->extent, output_);
}

// book-begin: evaluate
bool DlssRr::evaluate(const RayReconstructionInputs& in)
{
    if (!fits(in)) {
        if (!failure_logged_) log_error("DLSS Ray Reconstruction: not set up for these images (call resize first)");
        failure_logged_ = true;
        return false;
    }
    const ValidationOrigin origin("NGX evaluate");
    const auto readable = [](const GpuImage* image, VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT) {
        return image ? ngx_resource(*image, aspect, false) : NVSDK_NGX_Resource_VK{};
    };
    NVSDK_NGX_Resource_VK color = readable(in.frame.color);
    NVSDK_NGX_Resource_VK depth = readable(in.frame.depth, VK_IMAGE_ASPECT_DEPTH_BIT);
    NVSDK_NGX_Resource_VK motion = readable(in.frame.motion);
    NVSDK_NGX_Resource_VK output = ngx_resource(*in.frame.output, VK_IMAGE_ASPECT_COLOR_BIT, true);
    NVSDK_NGX_Resource_VK diffuse = readable(in.diffuse_albedo);
    NVSDK_NGX_Resource_VK specular = readable(in.specular_albedo);
    NVSDK_NGX_Resource_VK normal_roughness = readable(in.normal_roughness);
    NVSDK_NGX_Resource_VK distance = readable(in.specular_distance);
    NVSDK_NGX_Resource_VK reflected_motion = readable(in.specular_motion);
    const DlssOffsets offsets = dlss_offsets(in.frame.jitter);
    std::array<float, 16> view = dlss_rr_matrix(in.view), proj = dlss_rr_projection(in.proj);

    NVSDK_NGX_VK_DLSSD_Eval_Params info = {};
    info.pInColor = &color;
    info.pInOutput = &output;
    info.pInDepth = &depth;
    info.pInMotionVectors = &motion;
    info.pInDiffuseAlbedo = &diffuse;
    info.pInSpecularAlbedo = &specular;
    info.pInNormals = &normal_roughness;
    info.pInRoughness = &normal_roughness;   // packed; NVIDIA's sample names it twice as well
    if (in.specular_motion) {
        info.pInMotionVectorsReflections = &reflected_motion;
    } else if (in.specular_distance) {
        info.pInSpecularHitDistance = &distance;
        info.pInWorldToViewMatrix = view.data();
        info.pInViewToClipMatrix = proj.data();
    }
    NVSDK_NGX_Resource_VK responsive = readable(in.responsive);
    if (in.responsive) info.pInResponsivityMask = &responsive;
    info.InJitterOffsetX = offsets.jitter.x;
    info.InJitterOffsetY = offsets.jitter.y;
    info.InMVScaleX = offsets.motion_scale.x;
    info.InMVScaleY = offsets.motion_scale.y;
    info.InRenderSubrectDimensions = {render_.width, render_.height};
    info.InReset = in.frame.reset || fresh_ ? 1 : 0;
    info.InFrameTimeDeltaInMsec = in.frame.dt * 1000.0f;

    ngx_wait_for_everything(in.frame.cmd);
    const NVSDK_NGX_Result result = NGX_VULKAN_EVALUATE_DLSSD_EXT(in.frame.cmd, ngx_.handle, ngx_.parameters, &info);
    ngx_wait_for_everything(in.frame.cmd);
    if (result != NVSDK_NGX_Result_Success) {
        if (!failure_logged_) log_error("DLSS Ray Reconstruction: {}", ngx_result_text(result));   // once, not every frame
        failure_logged_ = true;
        return false;
    }
    fresh_ = false;
    return true;
}
// book-end: evaluate

uint64_t DlssRr::memory()
{
    void* pointer = nullptr;
    ngx_.capabilities->Get(NVSDK_NGX_Parameter_DLSSDGetStatsCallback, &pointer);
    unsigned long long bytes = 0;
    if (!pointer || reinterpret_cast<PFN_NVSDK_NGX_DLSS_GetStatsCallback>(pointer)(ngx_.capabilities) != NVSDK_NGX_Result_Success ||
        ngx_.capabilities->Get(NVSDK_NGX_Parameter_SizeInBytes, &bytes) != NVSDK_NGX_Result_Success) {
        return 0;
    }
    return bytes;
}

}   // namespace

std::unique_ptr<RayReconstruction> dlss_rr_create(Gpu& gpu, std::string& why_not, bool verbose)
{
    auto rr = std::make_unique<DlssRr>(gpu);
    if (!rr->start(why_not, verbose)) return nullptr;
    return rr;
}

std::vector<std::string> dlss_rr_device_extensions(VkPhysicalDevice device)
{
    return ngx_device_extensions(kRayReconstruction, device);
}

#endif
