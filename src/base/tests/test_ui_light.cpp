// Light for the user interface (base/ui_light.h), on pictures whose every pixel is known: coloured rectangles, over which the UI draws
// bars and panels. Each question is asked once more with a deliberate mistake, and then the answer has to be no.
//   test_ui_light [gpu]
#include "base/display_image.h"
#include "base/gpu.h"
#include "base/headless.h"
#include "base/ui.h"
#include "base/ui_light.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>

namespace {

struct Patch {
    glm::vec2 from, to;     // shares of the picture
    glm::ivec3 color;       // as the display stores it
};
using Draw = std::function<void(ImDrawList& list, glm::vec2 size)>;

struct Picture {
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgba;
    int at(uint32_t x, uint32_t y, uint32_t c) const { return rgba[(static_cast<size_t>(y) * width + x) * 4 + c]; }
};

bool g_quiet = false;
bool expect(bool right, const char* what, double found)
{
    if (!g_quiet) std::printf("%s %s: %.3f\n", right ? "  " : "NO", what, found);
    return right;
}

struct Rig {
    Gpu& gpu;
    DisplayImage display;
    Ui ui;
    bool good = false;

    Rig(Gpu& on, VkExtent2D size, uint32_t mistake) : gpu(on)
    {
        good = display_image_create(gpu, size, display) && ui_create(gpu, nullptr, false, ui);
        ui_light_break(mistake);
    }
    ~Rig()
    {
        ui_destroy(gpu, ui);
        display_image_destroy(gpu, display);
    }

    // The last one of some frames that are all the same.
    Picture shot(const std::vector<Patch>& below, const UiLight& light, const Draw& draw, uint32_t frames = 3)
    {
        const VkExtent2D size = display.extent;
        good = good && headless_run(gpu, frames, [&](VkCommandBuffer cmd, uint32_t, uint64_t) {
            ui_begin_frame(ui, size, 0);
            if (light.glow > 0 || light.backdrop) ui_light_want(light);
            draw(*ImGui::GetBackgroundDrawList(), ui_size());
            display_image_begin_frame(display, cmd);
            paint(cmd, below);
            ui_render(ui, cmd, display);
            display_image_end_frame(display, cmd);
        });
        Picture p = {size.width, size.height, {}};
        good = good && display_image_read_pixels(gpu, display, p.rgba);
        if (!good) p.rgba.assign(static_cast<size_t>(size.width) * size.height * 4, 0);
        return p;
    }

    void paint(VkCommandBuffer cmd, const std::vector<Patch>& below)
    {
        const VkRenderingAttachmentInfo color = {
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = display.view_ui,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = {.color = {.float32 = {0, 0, 0, 1}}},
        };
        const VkRenderingInfo rendering = {.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, display.extent}, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &color};
        vkCmdBeginRendering(cmd, &rendering);
        const glm::vec2 size(display.extent.width, display.extent.height);
        for (const Patch& p : below) {
            const glm::ivec2 from = glm::round(p.from * size), to = glm::round(p.to * size);
            const VkClearAttachment clear = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                                             .clearValue = {.color = {.float32 = {static_cast<float>(p.color.r) / 255, static_cast<float>(p.color.g) / 255, static_cast<float>(p.color.b) / 255, 1}}}};
            const VkClearRect rect = {{{from.x, from.y}, {static_cast<uint32_t>(to.x - from.x), static_cast<uint32_t>(to.y - from.y)}}, 0, 1};
            vkCmdClearAttachments(cmd, 1, &clear, 1, &rect);
        }
        vkCmdEndRendering(cmd);
    }
};

int most_apart(const Picture& a, const Picture& b, size_t* pixels = nullptr)
{
    int most = 0;
    size_t count = 0;
    for (size_t i = 0; i < a.rgba.size(); ++i) {
        const int d = std::abs(a.rgba[i] - b.rgba[i]);
        most = std::max(most, d);
        count += d != 0;
    }
    if (pixels) *pixels = count;
    return most;
}

constexpr ImU32 kBlue = IM_COL32(127, 216, 255, 255), kWhite = IM_COL32(255, 255, 255, 255), kInk = IM_COL32(4, 18, 27, 255);
constexpr ImU32 kPanel = IM_COL32(1, 6, 10, 200), kRow = IM_COL32(127, 216, 255, 25);
const std::vector<Patch> kGrey = {{{0, 0}, {1, 1}, {60, 70, 80}}}, kBlack;

// All that a screen has: panels one over the other, letters, slanted lines, a curve, a chosen row with dark words in it.
void some_screen(ImDrawList& list, glm::vec2 size)
{
    const float h = size.y;
    list.AddRectFilled({h * 0.03f, h * 0.1f}, {size.x * 0.9f, h * 0.9f}, kPanel);
    list.AddRectFilled({h * 0.05f, h * 0.3f}, {size.x * 0.8f, h * 0.36f}, kRow);
    list.AddRectFilled({h * 0.05f, h * 0.4f}, {size.x * 0.8f, h * 0.46f}, kWhite);
    for (int i = 0; i < 6; ++i) {
        const ImU32 color = i == 2 ? kInk : i == 4 ? IM_COL32(255, 107, 87, 180) : kBlue;
        list.AddText(ui_face(UiFace::SairaMedium), h * 0.04f, {h * 0.06f, h * (0.21f + 0.1f * static_cast<float>(i))}, color, "Lance 6,960 of 30 t");
    }
    list.AddLine({h * 0.02f, h * 0.15f}, {size.x * 0.7f, h * 0.87f}, kWhite, 1.7f);
    list.AddCircle({size.x * 0.5f, h * 0.7f}, h * 0.1f, kBlue, 64, 3);
    // Whoever asks ImGui's backend for another sampler puts everything back afterwards, the pipeline too.
    const ImGuiPlatformIO& backend = ImGui::GetPlatformIO();
    list.AddCallback(backend.DrawCallback_SetSamplerNearest, nullptr);
    list.AddText(ui_face(UiFace::SairaMedium), h * 0.04f, {h * 0.06f, h * 0.81f}, kWhite, "hard pixels");
    list.AddCallback(backend.DrawCallback_ResetRenderState, nullptr);
    list.AddText(ui_face(UiFace::SairaMedium), h * 0.04f, {h * 0.06f, h * 0.85f}, kBlue, "and soft ones");
}

// ---- What is right ------------------------------------------------------------------------------------------------------------------

// Every pixel the mean of those around it, by a bell curve, calculated the slow way: what the backdrop has to be, and the glow.
std::vector<float> blurred(const Picture& p, double sigma)
{
    const int w = static_cast<int>(p.width), h = static_cast<int>(p.height), reach = static_cast<int>(4 * sigma);
    std::vector<float> curve;
    double whole = 0;
    for (int i = -reach; i <= reach; ++i) curve.push_back(static_cast<float>(std::exp(-0.5 * i * i / (sigma * sigma)))), whole += curve.back();
    for (float& c : curve) c /= static_cast<float>(whole);
    const auto mirrored = [](int i, int n) {
        while (i < 0 || i >= n) i = i < 0 ? -1 - i : 2 * n - 1 - i;
        return i;
    };
    std::vector<float> across(static_cast<size_t>(w) * h * 3), out(across.size());
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) for (int i = -reach; i <= reach; ++i) {
        const size_t from = static_cast<size_t>(y) * w + mirrored(x + i, w), to = (static_cast<size_t>(y) * w + x) * 3;
        for (size_t c = 0; c < 3; ++c) across[to + c] += curve[i + reach] * p.rgba[from * 4 + c];
    }
    for (int y = 0; y < h; ++y) for (int i = -reach; i <= reach; ++i) {
        const float* from = &across[static_cast<size_t>(mirrored(y + i, h)) * w * 3];
        float* to = &out[static_cast<size_t>(y) * w * 3];
        for (size_t x = 0; x < static_cast<size_t>(w) * 3; ++x) to[x] += curve[i + reach] * from[x];
    }
    return out;
}

// ---- The questions ----------------------------------------------------------------------------------------------------------------

// The UI itself looks as it does without a glow, and whoever has asked for one leaves nothing behind in the next frame.
bool letters_stay(Rig& rig)
{
    const Picture direct = rig.shot(kGrey, {}, some_screen), layered = rig.shot(kGrey, {.glow = 1e-6f}, some_screen);
    size_t pixels = 0;
    const int seen = most_apart(direct, rig.shot(kGrey, {}, [](ImDrawList&, glm::vec2) {}));
    bool good = expect(seen > 150, "the UI, steps of 255 away from the picture below it", seen);
    good &= expect(most_apart(direct, layered, &pixels) <= 1, "the UI with the faintest glow, steps of 255 away from the UI without", most_apart(direct, layered));
    good &= expect(pixels == 0, "numbers that are not the same", static_cast<double>(pixels));
    const int glows = most_apart(direct, rig.shot(kGrey, {.glow = 0.5f}, some_screen)), after = most_apart(direct, rig.shot(kGrey, {}, some_screen));
    good &= expect(glows > 15, "with a glow it is another picture", glows);
    return expect(after == 0, "and the next frame, without, is as before", after) && good;
}

// Light beside a bright bar: most of it close by, less and less farther out, none far away.
bool a_bar_glows(Rig& rig)
{
    const Draw bar = [](ImDrawList& list, glm::vec2 size) { list.AddRectFilled({size.x * 0.1f, size.y * 0.5f}, {size.x * 0.9f, size.y * (0.5f + 10.0f / 1440)}, kBlue); };
    const Picture glows = rig.shot(kBlack, {.glow = 0.5f}, bar);
    const auto at = [&](double lines_of_1440) { return glows.at(glows.width / 2, static_cast<uint32_t>(glows.height * (0.5 - lines_of_1440 / 1440)), 2); };
    bool good = expect(at(3) >= 12 && at(3) <= 30, "blue 3 lines (of 1440) above a bar", at(3));
    good &= expect(at(10) >= 6 && at(10) <= 16, "10 lines", at(10));
    good &= expect(at(25) >= 1 && at(25) <= 5, "25 lines", at(25));
    good &= expect(at(90) == 0, "90 lines", at(90));
    int rises = 0;
    for (double d = 5; d < 90; ++d) rises += at(d + 1) > at(d);
    return good && expect(rises == 0, "places where it gets brighter farther out", rises);
}

// Dark panels, and rows whose ground is a tenth of a bright colour, leave everything around them alone.
bool dark_things_do_not(Rig& rig)
{
    const Draw panels = [](ImDrawList& list, glm::vec2 size) {
        list.AddRectFilled({size.x * 0.2f, size.y * 0.2f}, {size.x * 0.8f, size.y * 0.5f}, kPanel);
        list.AddRectFilled({size.x * 0.2f, size.y * 0.6f}, {size.x * 0.8f, size.y * 0.7f}, kRow);
        list.AddRectFilled({size.x * 0.2f, size.y * 0.8f}, {size.x * 0.8f, size.y * 0.85f}, IM_COL32(70, 76, 80, 255));
    };
    const int apart = most_apart(rig.shot(kGrey, {}, panels), rig.shot(kGrey, {.glow = 1}, panels));
    return expect(apart == 0, "what dark panels change", apart);
}

// Black letters on a white or an amber row stay as black as they are without a glow. And a panel over a bright bar hides its light as well.
bool words_stay_dark(Rig& rig)
{
    bool good = true;
    for (const ImU32 color : {kWhite, IM_COL32(255, 184, 77, 255)}) {
        for (const float letters : {28.0f, 42.0f, 60.0f}) {
            const Draw row = [&](ImDrawList& list, glm::vec2 size) {
                const float line = size.y / 1440, high = 2 * letters;
                list.AddRectFilled({0, 700 * line}, {size.x, (700 + high) * line}, color);
                list.AddText(ui_face(UiFace::SairaBroadBold), letters * line * ui_face_measures(UiFace::SairaBroadBold).size, {40 * line, (700 + 0.4f * letters) * line}, kInk, "Buy and fit 6,960 HMW");
            };
            const Picture direct = rig.shot(kBlack, {}, row), glows = rig.shot(kBlack, {.glow = 0.5f}, row);
            int most = 0;
            size_t dark = 0;
            const auto pixel = [&](float line) { return static_cast<uint32_t>(line * static_cast<float>(direct.height) / 1440); };
            for (uint32_t y = pixel(710); y < pixel(690 + 2 * letters); ++y) {
                for (uint32_t x = 0; x < direct.width; ++x) {
                    if (direct.at(x, y, 0) > 40) continue;
                    ++dark;
                    for (uint32_t c = 0; c < 3; ++c) most = std::max(most, glows.at(x, y, c) - direct.at(x, y, c));
                }
            }
            good &= expect(dark > 100, "dark pixels of words", static_cast<double>(dark));
            good &= expect(most <= 10, "light on dark words in a bright row, letters 28, 42, 60 lines high", most);
        }
    }
    const Draw hidden = [](ImDrawList& list, glm::vec2 size) {
        list.AddRectFilled({size.x * 0.3f, size.y * 0.5f}, {size.x * 0.7f, size.y * 0.51f}, kWhite);
        list.AddRectFilled({size.x * 0.1f, size.y * 0.3f}, {size.x * 0.9f, size.y * 0.7f}, IM_COL32(1, 6, 10, 255));
    };
    const int shows = most_apart(rig.shot(kGrey, {}, hidden), rig.shot(kGrey, {.glow = 1}, hidden));
    return expect(shows == 0, "light of a bar that lies under a panel", shows) && good;
}

// The glow is the one that the preview without a card calculates (ui_on_cpu.cpp): from the same two blurs, by the same rule. Over black the
// UI without a glow is what the blurs are made of.
bool glow_is_calculated(Rig& rig)
{
    const Draw bright = [](ImDrawList& list, glm::vec2 size) {
        const float line = size.y / 1440;
        list.AddRectFilled({0.1f * size.x, 200 * line}, {0.9f * size.x, 212 * line}, kBlue);
        list.AddRectFilled({0.3f * size.x, 400 * line}, {size.x, 490 * line}, kWhite);
        list.AddText(ui_face(UiFace::SairaBroadBold), 50 * line, {0.35f * size.x, 420 * line}, kInk, "Lance 6,960");
        list.AddText(ui_face(UiFace::SairaMedium), 100 * line, {0.1f * size.x, 700 * line}, IM_COL32(255, 107, 87, 255), "29");
        list.AddText(ui_face(UiFace::SairaMedium), 42 * line, {0.1f * size.x, 900 * line}, IM_COL32(185, 233, 255, 255), "Hold the trigger");
        list.AddLine({0.2f * size.x, 1000 * line}, {0.8f * size.x, 1300 * line}, kWhite, 4 * line);
    };
    const Picture direct = rig.shot(kBlack, {}, bright), glows = rig.shot(kBlack, {.glow = 0.5f}, bright);
    const double line = direct.height / 1440.0;
    const std::vector<float> narrow = blurred(direct, 4.5 * line), wide = blurred(direct, 14.5 * line);
    double most = 0, sum = 0;
    size_t where = 0;
    for (size_t i = 0; i < narrow.size(); i += 3) {
        const float around = std::max({narrow[i], narrow[i + 1], narrow[i + 2]}) / 255, farther = std::max({wide[i], wide[i + 1], wide[i + 2]}) / 255;
        const float outside = std::clamp(1 - 1.6f * around, 0.0f, 1.0f) * (1 - glm::smoothstep(0.4f, 0.55f, farther));
        for (size_t c = 0; c < 3; ++c) {
            const float is = direct.rgba[i / 3 * 4 + c] / 255.0f, glow = 0.5f * outside * (0.55f * narrow[i + c] + 0.45f * wide[i + c]) / 255;
            const double d = std::abs(255 * (is + glow * (1 - is)) - glows.rgba[i / 3 * 4 + c]);
            if (d > most) most = d, where = i / 3;
            sum += d;
        }
    }
    if (!g_quiet) std::printf("   farthest off at %zu, %zu\n", where % direct.width, where / direct.width);
    const bool alike = expect(most <= 8, "the glow, steps of 255 away from the calculated one, at most", most);
    return expect(sum / static_cast<double>(narrow.size()) < 0.4, "and in the mean", sum / static_cast<double>(narrow.size())) && alike;
}

// A thin line moves across by parts of a pixel. Its glow moves along: as bright at every place, and where the line is.
bool glow_moves_evenly(Rig& rig)
{
    double least = 1e9, most = 0, off = 0;
    for (int step = 0; step < 14; ++step) {
        const float x = static_cast<float>(rig.display.extent.width / 2) + 0.7f * static_cast<float>(step);
        const Draw line = [&](ImDrawList& list, glm::vec2 size) { list.AddLine({x, size.y * 0.1f}, {x, size.y * 0.9f}, kWhite, 2); };
        const Picture with = rig.shot(kBlack, {.glow = 1}, line, 1), without = rig.shot(kBlack, {}, line, 1);
        double sum = 0, middle = 0;
        for (uint32_t i = 0; i < with.width; ++i) {
            if (without.at(i, with.height / 2, 0) != 0) continue;       // the line itself, which is as it is
            const double d = with.at(i, with.height / 2, 0);
            sum += d, middle += d * (i + 0.5);
        }
        least = std::min(least, sum), most = std::max(most, sum);
        off = std::max(off, std::abs(middle / sum - x));
    }
    const bool even = expect(most / least < 1.15, "a moving line: brightest glow by faintest", most / least);
    return expect(off < 1.0, "pixels between the line and the middle of its glow, at most", off) && even;
}

const Draw kNothing = [](ImDrawList&, glm::vec2) {};
// Bright things first, and the backdrop over them: whatever is seen of them is in the backdrop.
const Draw kBehind = [](ImDrawList& list, glm::vec2 size) {
    some_screen(list, size);
    if (const ImTextureID behind = ui_backdrop()) list.AddImage(behind, {0, 0}, {size.x, size.y});
};

bool backdrop_is_soft(Rig& rig)
{
    const std::vector<Patch> edges = {{{0, 0}, {0.5f, 1}, {200, 120, 40}}, {{0.5f, 0}, {1, 1}, {20, 30, 60}}, {{0.6f, 0.3f}, {0.9f, 0.5f}, {250, 250, 250}}, {{0.2f, 0.9f}, {0.23f, 0.92f}, {255, 255, 255}}};
    const Picture sharp = rig.shot(edges, {}, kNothing), soft = rig.shot(edges, {.backdrop = true}, kBehind);
    const std::vector<float> truth = blurred(sharp, sharp.height / 72.0);
    double most = 0, mean_sharp = 0, mean_soft = 0, bend = 0;
    for (size_t i = 0; i < truth.size(); ++i) {
        const size_t at = i / 3 * 4 + i % 3;
        most = std::max(most, std::abs(static_cast<double>(soft.rgba[at]) - truth[i]));
        mean_sharp += sharp.rgba[at], mean_soft += soft.rgba[at];
    }
    for (uint32_t x = 1; x + 1 < soft.width; ++x) for (uint32_t y : {soft.height / 10, soft.height * 2 / 5}) bend = std::max(bend, std::abs(soft.at(x - 1, y, 0) - 2.0 * soft.at(x, y, 0) + soft.at(x + 1, y, 0)));
    const double n = static_cast<double>(truth.size());
    bool good = expect(most <= 4, "the backdrop, steps of 255 away from the calculated one", most);
    good &= expect(std::abs(mean_soft - mean_sharp) / n < 0.5, "its mean less that of the picture", (mean_soft - mean_sharp) / n);
    return expect(bend <= 2, "its sharpest bend from pixel to pixel", bend) && good;
}

// It can be drawn in pieces, each at its place, and is no lamp. Nor does a bright thing below it shine through.
bool backdrop_is_no_lamp(Rig& rig)
{
    const std::vector<Patch> bright = {{{0, 0}, {1, 1}, {40, 40, 40}}, {{0.2f, 0.2f}, {0.8f, 0.5f}, {250, 245, 240}}};
    const Draw piece = [](ImDrawList& list, glm::vec2 size) {
        const ImTextureID behind = ui_backdrop();
        if (!behind) return;
        list.AddRectFilled({size.x * 0.4f, size.y * 0.3f}, {size.x * 0.6f, size.y * 0.4f}, kWhite);
        list.PushClipRect({0, 0}, {size.x, size.y * 0.35f});
        list.AddImage(behind, {0, 0}, {size.x, size.y}, {0, 0}, {1, 1});
        list.PopClipRect();
        list.AddImage(behind, {0, size.y * 0.35f}, {size.x, size.y}, {0, 0.35f}, {1, 1}, kWhite);
    };
    const Picture whole = rig.shot(bright, {.backdrop = true}, kBehind), pieces = rig.shot(bright, {.backdrop = true}, piece);
    bool good = expect(most_apart(whole, pieces) <= 1, "the backdrop in two pieces, steps away from that in one", most_apart(whole, pieces));
    const int apart = most_apart(pieces, rig.shot(bright, {.glow = 1, .backdrop = true}, piece));
    return expect(apart <= 1, "what a glow changes at a bright backdrop", apart) && good;
}

// No memory for it: the UI is drawn as ever, and there is no backdrop. When there is some again, all is well after a while. And the
// window may change its size.
bool survives(Rig& rig)
{
    const Picture direct = rig.shot(kGrey, {}, some_screen);
    rig.gpu.out_of_memory = true;
    const Picture poor = rig.shot(kGrey, {.glow = 1, .backdrop = true}, kBehind);
    rig.gpu.out_of_memory = false;
    bool good = expect(most_apart(direct, poor) == 0, "without memory, steps away from the UI as ever", most_apart(direct, poor));
    const Picture rich = rig.shot(kGrey, {.glow = 1}, some_screen, 64);
    good &= expect(most_apart(direct, rich) > 20, "with memory again there is a glow", most_apart(direct, rich));
    for (const VkExtent2D size : {VkExtent2D{333, 1000}, VkExtent2D{64, 40}, VkExtent2D{3, 2}, VkExtent2D{1000, 333}}) {
        good &= expect(display_image_resize(rig.gpu, rig.display, size), "another size, lines", size.height);
        const Picture sharp = rig.shot(kGrey, {}, kNothing), soft = rig.shot(kGrey, {.glow = 1, .backdrop = true}, kBehind);
        good &= expect(most_apart(sharp, soft) <= 1, "a plain colour out of focus is the same colour", most_apart(sharp, soft));
    }
    return good;
}

}   // namespace

int main(int argc, char** argv)
{
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .validate_shaders = true, .present = false, .selector = argc > 1 ? argv[1] : ""}, gpu)) return 1;
    struct Question {
        const char* what;
        bool (*right)(Rig&);
        std::vector<VkExtent2D> sizes;
        std::vector<uint32_t> mistakes;     // with each of them the answer must be no
    };
    // 1440 lines and others: the small images then are not exactly a quarter.
    const Question questions[] = {
        {"the letters stay as they are", letters_stay, {{900, 1440}, {1280, 720}}, {1034}},
        {"a bar glows", a_bar_glows, {{500, 1440}, {500, 1080}, {333, 720}, {480, 2160}, {501, 1003}}, {1034}},
        {"dark things do not", dark_things_do_not, {{500, 1440}}, {kBreakUiAllShines}},
        {"words stay dark", words_stay_dark, {{500, 1440}, {500, 1080}}, {1038}},
        {"the glow is the one of the preview", glow_is_calculated, {{600, 1440}, {600, 1080}, {333, 720}}, {1032, 1033, 1034, 1038}},
        {"a glow moves evenly", glow_moves_evenly, {{300, 1440}, {300, 1080}}, {1031}},
        {"the backdrop is soft", backdrop_is_soft, {{600, 1440}, {600, 1080}, {640, 720}, {501, 611}}, {1031, 1032, 1033, kBreakUiBackdropLight, kBreakUiBackdropLate}},
        {"the backdrop is no lamp", backdrop_is_no_lamp, {{500, 1440}}, {kBreakUiBackdropShines}},
        {"it survives", survives, {{640, 720}}, {}},
    };
    int failures = 0;
    for (const Question& q : questions) {
        for (const VkExtent2D size : q.sizes) {
            std::printf("%s, %ux%u\n", q.what, size.width, size.height);
            Rig rig(gpu, size, 0);
            if (!q.right(rig) || !rig.good) ++failures, std::printf("FAIL %s\n", q.what);
        }
        for (const uint32_t mistake : q.mistakes) {
            g_quiet = true;
            Rig rig(gpu, q.sizes.front(), mistake);
            const bool noticed = !q.right(rig) && rig.good;
            g_quiet = false;
            std::printf("   mistake %u %s\n", mistake, noticed ? "is noticed" : "");
            if (!noticed) ++failures, std::printf("FAIL mistake %u is not noticed\n", mistake);
        }
    }
    gpu_destroy(gpu);
    if (validation_error_count() != 0) ++failures, std::printf("FAIL validation: %u errors\n", validation_error_count());
    if (failures == 0) std::printf("the light of the displays is right\n");
    return failures == 0 ? 0 : 1;
}
