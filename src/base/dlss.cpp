#include "base/dlss.h"

#include "base/log.h"
#include "base/ngx.h"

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

namespace {

constexpr NgxFeature kSuperResolution = {
    .name = "DLSS",
    .id = NVSDK_NGX_Feature_SuperSampling,
    .library = VKPLAY_DLSS_FILE,
    .extensions = &Gpu::dlss_extensions,
    .available = NVSDK_NGX_Parameter_SuperSampling_Available,
    .init_result = NVSDK_NGX_Parameter_SuperSampling_FeatureInitResult,
    .needs_driver = NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver,
    .driver_major = NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMajor,
    .driver_minor = NVSDK_NGX_Parameter_SuperSampling_MinDriverVersionMinor,
    .optimal_size = NVSDK_NGX_Parameter_DLSSOptimalSettingsCallback,
};

class Dlss final : public Upscaler {
public:
    explicit Dlss(Gpu& gpu) : gpu_(gpu), ngx_(gpu, kSuperResolution) {}
    bool start(std::string& why_not, bool verbose) { return ngx_.start(why_not, verbose); }

    VkExtent2D render_size(VkExtent2D output, UpscalerQuality quality) override { return ngx_.render_size(output, quality); }
    bool resize(VkExtent2D render, VkExtent2D output, UpscalerQuality quality) override;
    bool evaluate(const UpscalerInputs& in) override;

private:
    Gpu& gpu_;
    NgxSession ngx_;
    VkExtent2D render_ = {}, output_ = {};
    UpscalerQuality quality_ = UpscalerQuality::Quality;
    bool fresh_ = true;           // no frame seen since the feature was created
    bool failure_logged_ = false;
};

// book-begin: create-feature
bool Dlss::resize(VkExtent2D render, VkExtent2D output, UpscalerQuality quality)
{
    if (ngx_.handle && same_size(render, render_) && same_size(output, output_) && quality == quality_) return true;
    const ValidationOrigin origin("NGX create");
    ngx_.release();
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
        result = NGX_VULKAN_CREATE_DLSS_EXT1(gpu_.device, cmd, 1, 1, &ngx_.handle, ngx_.parameters, &info);
    });
    if (result != NVSDK_NGX_Result_Success || !submitted) {
        log_error("DLSS: cannot be set up for {}x{} to {}x{}: {}", render.width, render.height, output.width,
                  output.height, submitted ? ngx_result_text(result) : "the commands were not submitted");
        if (result == NVSDK_NGX_Result_Success) ngx_.release();
        ngx_.handle = nullptr;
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
    if (!ngx_.handle || !in.color || !in.depth || !in.motion || !in.output || !same_size(in.color->extent, render_) ||
        !same_size(in.depth->extent, render_) || !same_size(in.motion->extent, render_) || !same_size(in.output->extent, output_)) {
        if (!failure_logged_) log_error("DLSS: not set up for these images (call resize first)");
        failure_logged_ = true;
        return false;
    }
    const ValidationOrigin origin("NGX evaluate");
    NVSDK_NGX_Resource_VK color = ngx_resource(*in.color, VK_IMAGE_ASPECT_COLOR_BIT, false);
    NVSDK_NGX_Resource_VK depth = ngx_resource(*in.depth, VK_IMAGE_ASPECT_DEPTH_BIT, false);
    NVSDK_NGX_Resource_VK motion = ngx_resource(*in.motion, VK_IMAGE_ASPECT_COLOR_BIT, false);
    NVSDK_NGX_Resource_VK output = ngx_resource(*in.output, VK_IMAGE_ASPECT_COLOR_BIT, true);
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

    ngx_wait_for_everything(in.cmd);
    const NVSDK_NGX_Result result = NGX_VULKAN_EVALUATE_DLSS_EXT(in.cmd, ngx_.handle, ngx_.parameters, &info);
    ngx_wait_for_everything(in.cmd);
    if (result != NVSDK_NGX_Result_Success) {
        if (!failure_logged_) log_error("DLSS: {}", ngx_result_text(result));   // once, not every frame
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
    return ngx_instance_extensions(kSuperResolution);
}

std::vector<std::string> dlss_device_extensions(VkInstance instance, VkPhysicalDevice device)
{
    return ngx_device_extensions(kSuperResolution, instance, device);
}

#endif
