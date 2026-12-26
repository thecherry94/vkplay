// What the camera makes of a picture of light, without a GPU: automatic
// exposure, bloom, tone by area and tone mapping, by the renderer's own shaders translated
// to C++ and curves written independently.
//   camera_on_cpu <light.pfm> [option value]...
//     --bloom <share>  --width <0..1>  --exposure <stops>  --tonemapper <0..4>
//     --auto <strength>        automatic exposure, first frame
//     --local <strength>       tone by area
//     --sun <degrees>          and how high the sun stands, on which it depends how much of that acts
//     --white <share>          white balance
//     --out <picture.png>
//     --strips <0..1>          for the book: the third of the picture around this place, three
//                              times: without bloom, with a quarter of the share, with all of it
//     --compare <picture.png>  the renderer's own: at most --at-most of 255 off, --rms on average
// The light is what the renderer writes with --screenshot <file>.pfm.
#include "base/image_io.h"
#include "base/pfm.h"
#include "base/tests/auto_exposure_on_cpu.h"
#include "base/tests/bloom_on_cpu.h"
#include "base/tests/local_tone_on_cpu.h"
#include "base/tests/tone_curves.h"
#include "base/tonemap.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

int usage(const char* why)
{
    std::printf("%s\nusage: camera_on_cpu <light.pfm> [option value]... (see the top of camera_on_cpu.cpp)\n", why);
    return 2;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc < 2 || argc % 2 != 0) return usage("no picture of light");
    BloomSettings bloom;
    ExposureSettings automatic = {.strength = 0};
    float stops = 0, local = 0, share_of_local = 1;
    int mapper = 0;
    double at_most = 3, rms_limit = 0.5, strips = -1;
    std::string out, compare;
    for (int i = 2; i < argc; i += 2) {
        const std::string option = argv[i], value = argv[i + 1];
        const float number = static_cast<float>(std::atof(value.c_str()));
        if (option == "--bloom") bloom.share = number;
        else if (option == "--width") bloom.width = number;
        else if (option == "--exposure") stops = number;
        else if (option == "--tonemapper") mapper = static_cast<int>(number);
        else if (option == "--auto") automatic.strength = number;
        else if (option == "--local") local = number;
        else if (option == "--sun") share_of_local = local_tone_share(number);
        else if (option == "--white") automatic.white = number;
        else if (option == "--out") out = value;
        else if (option == "--strips") strips = number;
        else if (option == "--compare") compare = value;
        else if (option == "--at-most") at_most = number;
        else if (option == "--rms") rms_limit = number;
        else return usage("unknown option");
    }
    FloatImage light;
    if (!read_pfm(argv[1], light)) return 1;
    CpuImage picture({light.width, light.height});
    for (size_t i = 0; i < picture.pixels.size(); ++i) picture.pixels[i] = {light.rgb[3 * i], light.rgb[3 * i + 1], light.rgb[3 * i + 2], 1};

    CpuExposure eye;
    local *= share_of_local;
    glm::dvec3 white(1);
    if (automatic.strength > 0 || local > 0 || automatic.white > 0) {
        const CpuExposure::Answer found = eye.frame(picture, automatic, 0, true);
        if (automatic.strength > 0) std::printf("brightness 2^%.2f, automatic exposure %+.2f stops\n", static_cast<double>(found.brightness), static_cast<double>(found.stops));
        stops += found.stops;
        if (automatic.white > 0) {
            white = {eye.memory.red, eye.memory.green, eye.memory.blue};
            std::printf("light %.2f stops warmer than white: red x %.3f, green x %.3f, blue x %.3f\n", static_cast<double>(eye.memory.warm), white.r, white.g, white.b);
        }
    }
    bloom = bloom_settings_checked(bloom);
    CpuImage glow({1, 1});
    if (bloom.share > 0) glow = bloom_on_cpu(picture, bloom);
    CpuLocalTone areas;
    if (local > 0) areas = local_tone_on_cpu(picture, eye.memory, {.strength = local}, {.glow_share = bloom.share, .stops = stops, .white = automatic.white > 0}, &glow);
    std::vector<uint8_t> pixels(picture.pixels.size() * 4, 255);
    for (uint32_t y = 0; y < light.height; ++y) {
        for (uint32_t x = 0; x < light.width; ++x) {
            uint32_t from = x;
            float share = bloom.share;
            if (strips >= 0) {
                const uint32_t third = std::max(light.width / 3, 1u), strip = std::min(x / third, 2u);
                const double left = std::clamp(strips * light.width - 0.5 * third, 0.0, double(light.width - third));
                if (x % third < 3 && strip > 0) continue;      // a white line between them
                from = std::min(static_cast<uint32_t>(left) + x - strip * third, light.width - 1);
                share *= strip == 0 ? 0.0f : strip == 1 ? 0.25f : 1.0f;
            }
            glm::dvec3 c = glm::dvec3(with_glow(picture, glow, share, from, y)) * std::exp2(static_cast<double>(stops)) * white;
            if (local > 0) c *= std::exp2(stops_by_area(areas.lines, c, from, y));
            const glm::dvec3 shown = tone_curve(mapper, c);
            for (int k = 0; k < 3; ++k) pixels[(size_t{y} * light.width + x) * 4 + static_cast<size_t>(k)] = static_cast<uint8_t>(encode(shown[k]));
        }
    }
    if (!out.empty() && !write_png(out, light.width, light.height, pixels.data())) return 1;
    if (compare.empty()) return 0;

    uint32_t width = 0, height = 0;
    std::vector<uint8_t> other;
    if (!read_image(compare, width, height, other)) return 1;
    if (width != light.width || height != light.height) return usage("the pictures have different sizes");
    int worst = 0;
    double squares = 0;
    for (size_t i = 0; i < pixels.size(); ++i) {
        const int off = std::abs(int{pixels[i]} - int{other[i]});
        worst = std::max(worst, off);
        squares += off * off;
    }
    const double rms = std::sqrt(squares / (0.75 * static_cast<double>(pixels.size())));
    const bool same = worst <= at_most && rms <= rms_limit;
    std::printf("worst %d, rms %.3f of 255: picture %s\n", worst, rms, same ? "ok" : "WRONG");
    return same ? 0 : 1;
}
