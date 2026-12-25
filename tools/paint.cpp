#include "paint.h"

#include "base/image_io.h"

#include <stb_image_write.h>   // its code is compiled into image_io.cpp

#include <atomic>
#include <cstdio>
#include <string_view>

namespace fs = std::filesystem;
using glm::vec3;

namespace {

fs::path g_out;
std::atomic<bool> g_ok = true;          // several pictures may be painted side by side

}   // namespace

void paint_into(const fs::path& folder)
{
    g_out = folder;
    g_ok = true;
}
bool paint_ok() { return g_ok; }

Field::Field(int width, int height, const std::function<float(float, float)>& f) : w(width), h(height), v(static_cast<size_t>(width) * height)
{
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            v[static_cast<size_t>(y) * w + x] = f((static_cast<float>(x) + 0.5f) / static_cast<float>(w), (static_cast<float>(y) + 0.5f) / static_cast<float>(h));
        }
    }
}

void save(const char* name, int w, int h, const std::vector<uint8_t>& rgba, int quality)
{
    std::vector<uint8_t> bytes;
    const auto collect = [](void* out, void* data, int n) {
        const auto* from = static_cast<uint8_t*>(data);
        auto* to = static_cast<std::vector<uint8_t>*>(out);
        to->insert(to->end(), from, from + n);
    };
    const bool png = std::string_view(name).ends_with(".png");
    const int done = png ? stbi_write_png_to_func(collect, &bytes, w, h, 4, rgba.data(), w * 4)
                         : stbi_write_jpg_to_func(collect, &bytes, w, h, 4, rgba.data(), quality);
    std::FILE* file = done ? std::fopen((g_out / name).string().c_str(), "wb") : nullptr;
    const bool written = file && std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    if (file) std::fclose(file);
    if (!written) std::printf("cannot write %s\n", name);
    if (!written) g_ok = false;
}

void save_color(const char* name, int w, int h, const std::function<vec3(int, int)>& color, int quality)
{
    std::vector<uint8_t> rgba;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const vec3 c = color(x, y);
            rgba.insert(rgba.end(), {byte(to_srgb(c.x)), byte(to_srgb(c.y)), byte(to_srgb(c.z)), 255});
        }
    }
    save(name, w, h, rgba, quality);
}

void save_orm(const char* name, int w, int h, const std::function<vec3(int, int)>& orm)
{
    std::vector<uint8_t> rgba;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const vec3 c = orm(x, y);
            rgba.insert(rgba.end(), {byte(c.x), byte(c.y), byte(c.z), 255});
        }
    }
    save(name, w, h, rgba, 88);
}

void save_normal(const char* name, const Field& height, float pixel, int quality)
{
    std::vector<uint8_t> rgba;
    for (int y = 0; y < height.h; ++y) {
        for (int x = 0; x < height.w; ++x) {
            const float dx = (height.at(x + 1, y) - height.at(x - 1, y)) / (2 * pixel);
            const float up = (height.at(x, y - 1) - height.at(x, y + 1)) / (2 * pixel);
            const vec3 n = glm::normalize(vec3(-dx, -up, 1));
            rgba.insert(rgba.end(), {byte(n.x * 0.5f + 0.5f), byte(n.y * 0.5f + 0.5f), byte(n.z * 0.5f + 0.5f), 255});
        }
    }
    save(name, height.w, height.h, rgba, quality);
}

float hollow(const Field& f, int x, int y, int reach, float depth)
{
    float sum = 0;
    for (const auto& [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}}) {
        sum += f.at(x + dx * reach, y + dy * reach);
    }
    return saturate((sum / 8 - f.at(x, y)) / depth);
}

void grade(const fs::path& from, const char* to, const std::function<vec3(vec3)>& change)
{
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> rgba;
    if (!read_image(from, w, h, rgba)) {
        g_ok = false;
        return;
    }
    if (change) {
        for (size_t i = 0; i < rgba.size(); i += 4) {
            const vec3 c = change({to_linear(static_cast<float>(rgba[i]) / 255.0f), to_linear(static_cast<float>(rgba[i + 1]) / 255.0f),
                                   to_linear(static_cast<float>(rgba[i + 2]) / 255.0f)});
            for (int k = 0; k < 3; ++k) rgba[i + k] = byte(to_srgb(c[k]));
        }
    }
    save(to, static_cast<int>(w), static_cast<int>(h), rgba, 84);
}

std::function<vec3(vec3)> levels(float middle, float to, float contrast, vec3 tint, float keep_color)
{
    return [=](vec3 c) {
        const float grey = glm::dot(c, vec3(0.2126f, 0.7152f, 0.0722f));
        const float k = to * std::pow(std::max(grey, 0.001f) / middle, contrast) / std::max(grey, 0.001f);
        return glm::clamp(glm::mix(vec3(grey), c, keep_color) * k * tint, vec3(0.02f), vec3(0.58f));
    };
}
